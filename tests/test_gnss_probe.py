import importlib.util
from pathlib import Path
import hashlib
import os
from tempfile import TemporaryDirectory
import unittest
from unittest import mock
from xml.etree import ElementTree

probe = Path(__file__).resolve().parents[1] / 'compat/gnss/run-probe.py'
spec = importlib.util.spec_from_file_location('g955n_gnss_probe', probe)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

SOURCE = '''<?xml version="1.0" encoding="utf-8"?>
<glgps xmlns="http://www.glpals.com/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
       xsi:schemaLocation="http://www.glpals.com/ glconfig.xsd">
  <hal PortName="lhd" NvStorageDir="/data/vendor/gps/" SuplEnable="true" />
  <gll WarmStandbyTimeout1Seconds="300" />
</glgps>
'''


class GnssConfiguration(unittest.TestCase):
    def test_vendor_namespace_is_not_reserialized(self):
        updated = module.make_config(SOURCE, Path('/run/g955n-example'))
        self.assertEqual(SOURCE.split('<hal ')[0], updated.split('<hal ')[0])
        self.assertIn('<gll WarmStandbyTimeout1Seconds="300" />', updated)
        self.assertNotIn('ns0:', updated)
        hal = ElementTree.fromstring(updated).find('{http://www.glpals.com/}hal')
        self.assertEqual(hal.attrib['NvStorageDir'], '/data/vendor/gps/')
        self.assertEqual(hal.attrib['CtrlPipe'], '/run/g955n-example/ctrl')
        self.assertEqual(hal.attrib['SuplEnable'], 'false')
        self.assertEqual(hal.attrib['SensorsEnable'], 'false')

    def test_refuses_to_open_the_hubs_serial_port(self):
        with self.assertRaisesRegex(ValueError, 'shared location hub'):
            module.make_config(SOURCE.replace('PortName="lhd"', 'PortName="/dev/ttyBCM"'),
                               Path('/run/g955n-example'))


class LtoCache(unittest.TestCase):
    def test_only_the_phones_configured_fresh_data_is_accepted(self):
        path = probe.with_name('lto.py')
        lto_spec = importlib.util.spec_from_file_location('gnss_lto', path)
        lto = importlib.util.module_from_spec(lto_spec)
        lto_spec.loader.exec_module(lto)
        config = b'XTRA_SERVER_1=http://gllto1.glpals.com/4day/v5/latest/lto2.dat\n'
        data = b'x' * 600
        metadata = {
            'config_sha256': hashlib.sha256(config).hexdigest(),
            'sha256': hashlib.sha256(data).hexdigest(),
            'source': 'https://gllto1.glpals.com/4day/v5/latest/lto2.dat',
            'downloaded_at': 99,
            'modified_at': 98,
        }
        self.assertTrue(lto.valid_metadata(metadata, data, config, 100))
        self.assertFalse(lto.valid_metadata(metadata, data, config, 100 + lto.VALIDITY))
        self.assertFalse(lto.valid_metadata(metadata, data + b'x', config, 100))
        with self.assertRaises(RuntimeError):
            lto.sources(b'XTRA_SERVER_1=http://unreviewed.invalid/4day/v5/latest/lto2.dat\n')


class WifiAssistance(unittest.TestCase):
    def setUp(self):
        mock_gi = mock.Mock()
        with mock.patch.dict('sys.modules', {'gi': mock_gi, 'gi.repository': mock_gi.repository}):
            assistance_spec = importlib.util.spec_from_file_location(
                'gnss_assistance', probe.with_name('assistance.py'))
            self.assistance = importlib.util.module_from_spec(assistance_spec)
            assistance_spec.loader.exec_module(self.assistance)

    def test_recent_access_points_exclude_stale_private_and_opt_out_entries(self):
        m = self.assistance
        points = {
            'old': {'HwAddress': '10:00:00:00:00:01', 'LastSeen': 100},
            'unknown': {'HwAddress': '10:00:00:00:00:02', 'LastSeen': -1},
            'private': {'HwAddress': '12:00:00:00:00:03', 'LastSeen': 498},
            'nomap': {'HwAddress': '10:00:00:00:00:04', 'LastSeen': 499, 'Ssid': b'wifi_nomap'},
            'future': {'HwAddress': '10:00:00:00:00:05', 'LastSeen': 501},
            'weaker': {'HwAddress': '10:00:00:00:00:06', 'LastSeen': 499, 'Strength': 20},
            'stronger': {'HwAddress': '10:00:00:00:00:07', 'LastSeen': 498, 'Strength': 90},
        }
        def properties(_bus, _name, path, *_args):
            return {'Ssid': b'wifi', **points[path]}
        # CLOCK_BOOTTIME is Linux-only; provide the numeric Linux clock ID on macOS.
        with mock.patch.object(m.time, 'CLOCK_BOOTTIME', 7, create=True), \
             mock.patch.object(m.time, 'clock_gettime', return_value=500), \
             mock.patch.object(m, 'call', side_effect=properties):
            self.assertEqual(m.recent_wifi_points(None, list(points)), [
                {'macAddress': '10:00:00:00:00:07'},
                {'macAddress': '10:00:00:00:00:06'},
            ])

    def test_disabling_location_during_scan_prevents_network_lookup(self):
        m = self.assistance
        with TemporaryDirectory() as directory, mock.patch.dict('os.environ', {'STATE_DIRECTORY': directory}):
            seed = Path(directory) / 'seed'
            seed.write_bytes(b'old')
            os.utime(seed, (1, 1))
            with mock.patch.object(m, 'location_enabled', side_effect=[True, False]), \
                 mock.patch.object(m, 'wifi_points', return_value=[{}, {}]), \
                 mock.patch.object(m, 'cell_towers', return_value=[]), \
                 mock.patch.object(m, 'lookup') as lookup:
                m.main()
                lookup.assert_not_called()
            self.assertFalse(seed.exists())

    def test_stale_results_wait_for_a_scan_and_use_new_access_points(self):
        m = self.assistance
        bus = mock.Mock()
        points = [{'macAddress': '10:00:00:00:00:01'}, {'macAddress': '10:00:00:00:00:02'}]
        with mock.patch.object(m, 'call', side_effect=[
                 ['/wifi'], ['/old'], 100, 120, ['/new'],
             ]), mock.patch.object(m, 'recent_wifi_points', side_effect=[[], points]) as select:
            self.assertEqual(m.wifi_points(bus), points)
            self.assertEqual(select.call_args.args[1], ['/new', '/old'])
        self.assertEqual(bus.call_sync.call_args.args[3], 'RequestScan')


class HubReadiness(unittest.TestCase):
    def setUp(self):
        lto = mock.Mock()
        with mock.patch.dict('sys.modules', {'lto': lto, 'run_probe': module}):
            serve_spec = importlib.util.spec_from_file_location('gnss_serve', probe.with_name('serve.py'))
            self.serve = importlib.util.module_from_spec(serve_spec)
            serve_spec.loader.exec_module(self.serve)

    def test_cold_start_waits_for_the_shared_fifo(self):
        serve = self.serve
        with TemporaryDirectory() as temporary:
            state = mock.MagicMock(spec=Path)
            state.is_symlink.return_value = False
            state.stat.return_value.st_uid = 0
            fifo = Path(temporary) / 'hub.fifo'
            state.__truediv__.return_value = fifo
            with self.assertRaisesRegex(SystemExit, 'did not create'):
                serve.wait_for_hub(state, timeout=0)
            with mock.patch.object(serve.time, 'sleep', side_effect=lambda _: os.mkfifo(fifo)) as sleep:
                serve.wait_for_hub(state)
                sleep.assert_called_once()

            fifo.unlink()
            fifo.touch()
            with self.assertRaisesRegex(SystemExit, 'Unexpected type'):
                serve.wait_for_hub(state)

    def test_unexpected_engine_exit_is_a_failing_relay(self):
        peer, stream = mock.Mock(), mock.Mock()
        engine = mock.Mock()
        engine.poll.return_value = 1
        with mock.patch.object(self.serve.select, 'select', return_value=([], [], [])):
            with self.assertRaisesRegex(self.serve.EngineExited, 'engine exited.*status 1'):
                self.serve.relay(peer, stream, engine, mock.Mock())

    def test_normal_client_disconnect_takes_precedence_over_child_exit(self):
        peer, stream, engine = mock.Mock(), mock.Mock(), mock.Mock()
        with mock.patch.object(self.serve.select, 'select', return_value=([peer], [], [])):
            self.serve.relay(peer, stream, engine, mock.Mock())
        engine.poll.assert_not_called()


class HubRecovery(unittest.TestCase):
    def test_recovery_restarts_once_per_cooldown(self):
        with mock.patch.dict('sys.modules', {'run_probe': module}):
            recover_spec = importlib.util.spec_from_file_location(
                'gnss_recover', probe.with_name('recover-mainline.py'))
            recovery = importlib.util.module_from_spec(recover_spec)
            recover_spec.loader.exec_module(recovery)
        with TemporaryDirectory() as directory, mock.patch.object(recovery.subprocess, 'run') as run:
            stamp = Path(directory) / 'last-attempt'
            recovery.recover(stamp, 100)
            recovery.recover(stamp, 101)
            run.assert_called_once_with(['systemctl', '--no-block', 'try-restart', recovery.HUB],
                                        check=True, timeout=5)
            recovery.recover(stamp, 100 + recovery.COOLDOWN)
            self.assertEqual(run.call_count, 2)


if __name__ == '__main__':
    unittest.main()

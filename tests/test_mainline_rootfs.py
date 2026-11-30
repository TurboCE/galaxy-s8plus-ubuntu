"""Check that the offline 6.18 profile stages the native Ubuntu services."""

import importlib.util
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


source = Path(__file__).resolve().parents[1] / 'image/stage-ubuntu-hardware.py'
spec = importlib.util.spec_from_file_location('stage_ubuntu_hardware', source)
hardware = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hardware)


class MainlineRootfsTests(unittest.TestCase):
    def test_nfc_dbus_activation_checks_the_daemon_release(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            root = base / 'rootfs'
            root.mkdir()
            candidate = base / 'neard'
            candidate.write_bytes(b'org.neard.Adapter\0StartPollLoop\0')
            exported = root / 'usr/share/dbus-1/system-services/org.neard.service'
            with patch.object(hardware, 'arm64_elf', return_value=True), \
                 patch.object(hardware.subprocess, 'check_output', return_value='0.19\n'):
                with self.assertRaisesRegex(ValueError, 'reviewed neard 0.20'):
                    hardware.install_mainline_nfc(root, candidate)
            self.assertFalse(exported.exists())
            self.assertFalse((root / 'usr/local/libexec/neard').exists())
            with patch.object(hardware, 'arm64_elf', return_value=True), \
                 patch.object(hardware.subprocess, 'check_output', return_value='0.20\n'):
                hardware.install_mainline_nfc(root, candidate)
                hardware.install_mainline_nfc(root, candidate)
            self.assertIn('SystemdService=g955n-neard.service', exported.read_text())
            self.assertIn('DefaultPowered = false', (root / 'etc/neard/main.conf').read_text())
            self.assertIn('ConstantPoll = false', (root / 'etc/neard/main.conf').read_text())
            self.assertFalse((root / 'etc/systemd/system/multi-user.target.wants/g955n-neard.service').exists())

    def test_mainline_gnss_stages_the_matching_socket_and_geoclue_profile(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            (root / 'etc').mkdir()
            (root / 'etc/group').write_text('geoclue:x:104:\n')
            client = root / 'hal-probe'
            client.write_bytes(b'/vendor/lib64/hw/gps.default.so GPS XTRA injection result --serve')
            with patch.object(hardware, 'arm64_elf', return_value=True):
                hardware.install_gnss(root, client, mainline=True)
                hardware.install_gnss(root, client, mainline=True)
            units = root / 'etc/systemd/system'
            self.assertTrue((units / 'sockets.target.wants/g955n-gnss-mainline.socket').exists())
            self.assertFalse((units / 'sockets.target.wants/g955n-gnss.socket').exists())
            self.assertTrue((root / 'usr/local/lib/g955n-gnss/serve-mainline.py').is_file())
            lto = units / 'g955n-gnss-lto-mainline.service'
            self.assertIn('lto.py --mainline', lto.read_text())
            self.assertIn(lto.name, (units / 'g955n-gnss-mainline@.service').read_text())
            recover = units / 'g955n-gnss-recover-mainline@.service'
            self.assertIn('recover-mainline.py', recover.read_text())
            self.assertIn('OnFailure=g955n-gnss-recover-mainline@%n.service',
                          (units / 'g955n-gnss-mainline@.service').read_text())
            self.assertFalse((units / 'g955n-gnss-lto.service').exists())
            profile = root / 'etc/geoclue/conf.d/80-g955n-location.conf'
            self.assertIn('nmea-socket=/run/g955n-gnss/nmea.sock', profile.read_text())

    def test_native_services_and_manual_suspend_are_staged(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            wifi = root / 'system/etc/wifi'
            bluetooth = root / 'usr/lib/firmware/samsung/g955n/bcm4361B0_semco.hcd'
            for file in (
                root / 'usr/bin/wpctl', root / 'usr/bin/zenity', bluetooth,
                wifi / 'bcmdhd_sta.bin_b0', wifi / 'nvram.txt_r02j_b0', wifi / 'bcmdhd_clm.blob',
            ):
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(file.name.encode())
            units = root / 'etc/systemd/system'
            units.mkdir(parents=True)
            for unit in ('sleep.target', 'suspend.target', 'hibernate.target', 'hybrid-sleep.target'):
                (units / unit).symlink_to('/dev/null')

            with patch.object(hardware, 'digest', side_effect=[
                '56c7c64290132add7720ce98a0e0ee55a73452c6f41fba5c23d3eea3b2cc5a49',
                '343fb252959cf643dde61e16967aaeea82012301b5033262cb3547a8736d5a92',
            ] * 2):
                hardware.install_mainline618(root)
                hardware.install_mainline618(root)

            firmware = root / 'usr/lib/firmware/brcm'
            for extension in ('bin', 'txt', 'clm_blob'):
                alias = firmware / f'brcmfmac4361b0-pcie.samsung,dream2lteks.{extension}'
                self.assertEqual(alias.readlink(), Path(f'brcmfmac4361b0-pcie.{extension}'))
                self.assertTrue(alias.is_file())
            self.assertFalse((root / hardware.WIREPLUMBER).is_symlink())
            self.assertFalse((units / 'sleep.target').is_symlink())
            self.assertFalse((units / 'suspend.target').is_symlink())
            self.assertTrue((units / 'hibernate.target').is_symlink())
            self.assertTrue((units / 'hybrid-sleep.target').is_symlink())
            self.assertTrue((units / 'graphical.target.wants/g955n-power-key.service').exists())
            self.assertTrue((units / 'multi-user.target.wants/g955n-mainline-speaker.service').exists())
            self.assertFalse((units / 'sockets.target.wants/g955n-gnss.socket').exists())
            for unit in ('g955n-power-key.service', 'systemd-suspend.service'):
                config = units / (unit + '.d') / '50-g955n-mainline-suspend.conf'
                self.assertIn('ConditionKernelCommandLine=g955n.desktop_suspend=1', config.read_text())
                self.assertIn('12860000.decon-handoff/drm', config.read_text())
            self.assertIn('[wifi]', (root / 'etc/geoclue/conf.d/70-g955n-network-location.conf').read_text())

    def test_legacy_wireplumber_mask_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            mask = root / hardware.WIREPLUMBER
            mask.parent.mkdir(parents=True)
            mask.symlink_to('/dev/null')
            with self.assertRaisesRegex(ValueError, 'requires stock PipeWire'):
                hardware.install_mainline618(root)
            self.assertEqual(mask.readlink(), Path('/dev/null'))

    def test_module_release_is_verified_before_installing(self):
        release = '6.18.0-g955n-usb-r98'
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            root = base / 'rootfs'
            modules = base / release
            for name in (
                'kernel/drivers/gpu/drm/tiny/g955n-decon-handoff.ko',
                'kernel/sound/soc/samsung/g955n-abox-speaker.ko',
                'modules.order',
            ):
                file = modules / name
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(name)
            (modules / 'build').symlink_to('/work/source')
            destination = root / 'usr/lib/modules' / release
            overlay = modules / 'updates'
            overlay.mkdir()
            (overlay / 'out-of-tree').symlink_to('/elsewhere')
            with self.assertRaisesRegex(ValueError, 'local to the release'):
                hardware.install_mainline_modules(root, modules)
            (overlay / 'out-of-tree').unlink()

            with patch.object(hardware.subprocess, 'check_output', return_value='wrong-release SMP\n'):
                with self.assertRaisesRegex(ValueError, 'Kernel module release mismatch'):
                    hardware.install_mainline_modules(root, modules)
            self.assertFalse(destination.exists())

            with patch.object(hardware.subprocess, 'check_output', return_value=f'{release} SMP\n'), \
                 patch.object(hardware.subprocess, 'run') as depmod:
                hardware.install_mainline_modules(root, modules)
                hardware.install_mainline_modules(root, modules)
            self.assertTrue((destination / 'modules.order').is_file())
            self.assertFalse((destination / 'build').is_symlink())
            depmod.assert_called_with(['chroot', str(root), '/usr/sbin/depmod', release],
                                      check=True, umask=0o022)

    def test_backlight_service_requires_the_matching_panel_module(self):
        release = '6.18.0-g955n-usb-r100-vpn2'
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            root = base / 'rootfs'
            modules = base / release
            for name in (
                'kernel/drivers/gpu/drm/tiny/g955n-decon-handoff.ko',
                'kernel/sound/soc/samsung/g955n-abox-speaker.ko',
                'updates/g955n-panel/g955n-dsim-backlight.ko',
                'modules.order',
            ):
                file = modules / name
                file.parent.mkdir(parents=True, exist_ok=True)
                file.touch()
            service = 'g955n-panel-backlight.service'
            unit_dir = root / 'etc/systemd/system'

            with patch.object(hardware.subprocess, 'check_output', side_effect=[
                f'{release} SMP\n', f'{release} SMP\n', f'{release} SMP\n',
                'read_calibration:Verify panel calibration\n',
            ]), patch.object(hardware.subprocess, 'run'):
                with self.assertRaisesRegex(ValueError, 'OLED backlight module'):
                    hardware.install_mainline_modules(root, modules)
            self.assertFalse((unit_dir / service).exists())

            def modinfo(command, **kwargs):
                if 'parm' in command:
                    return 'read_calibration:Verify panel calibration\nenable_backlight:Register panel\n'
                return f'{release} SMP\n'

            with patch.object(hardware.subprocess, 'check_output', side_effect=modinfo), \
                 patch.object(hardware.subprocess, 'run') as commands:
                hardware.install_mainline_modules(root, modules)
                hardware.install_mainline_modules(root, modules)
            self.assertIn('Before=display-manager.service', (unit_dir / service).read_text())
            self.assertEqual((unit_dir / 'graphical.target.wants' / service).readlink(),
                             Path('..') / service)
            commands.assert_called_with(
                ['chroot', str(root), '/usr/sbin/modprobe', '--show-depends',
                 '--set-version', release, 'g955n-dsim-backlight'], check=True)

    def test_dual_camera_staging_checks_firmware_and_streaming_build(self):
        release = '6.18.0-g955n-usb-r100-vpn2'
        payload = b'a' * 228944
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            firmware = root / 'firmware.bin'
            firmware.write_bytes(payload)
            mask = root / 'etc/udev/rules.d/60-persistent-v4l.rules'
            mask.parent.mkdir(parents=True)
            mask.symlink_to('/dev/null')
            with self.assertRaisesRegex(ValueError, 'verified stock.*firmware'):
                hardware.install_mainline_camera(root, release, firmware)
            self.assertTrue(mask.is_symlink())

            def modinfo(args, **kwargs):
                field, module = args[-2:]
                if field == 'vermagic':
                    return release + ' SMP'
                if field == 'parm':
                    return 'video: enable streaming'
                if field == 'depends':
                    return 'videobuf2-vmalloc' if module == 'g955n-csis1-link-test' else 'v4l2-async'
                if field == 'filename':
                    return f'/lib/modules/{release}/updates/{module}.ko'
                return 'of:N*T*Csamsung,exynos8895-camera-spi'

            with patch.object(hardware, 'C3_SHA256', hashlib.sha256(payload).hexdigest()), \
                 patch.object(hardware.subprocess, 'check_output', side_effect=modinfo), \
                 patch.object(hardware.subprocess, 'run') as gst:
                gst.return_value.returncode = 1
                with self.assertRaisesRegex(ValueError, 'Expected rear camera support'):
                    hardware.install_mainline_camera(root, release, firmware)
                self.assertFalse((root / 'usr/local/bin/g955n-camera-preview').exists())
                self.assertTrue(mask.is_symlink())
                gst.return_value.returncode = 0
                hardware.install_mainline_camera(root, release, firmware)
                hardware.install_mainline_camera(root, release, firmware)

            self.assertFalse(mask.is_symlink())
            self.assertEqual((root / 'usr/lib/firmware/samsung/companion_fw_2l2_3h1.bin').read_bytes(), payload)
            self.assertTrue((root / 'usr/local/bin/g955n-camera-preview').stat().st_mode & 0o111)
            for name in ('g955n-camera-preview.desktop', 'g955n-rear-camera-preview.desktop'):
                self.assertTrue((root / 'usr/local/share/applications' / name).is_file())
            unit = root / 'etc/systemd/system/multi-user.target.wants/g955n-csis1-video.service'
            self.assertTrue(unit.exists())
            gst.assert_any_call(['chroot', str(root), '/usr/bin/gst-inspect-1.0',
                                 '--exists', 'bayer2rgb'], check=True)

    def test_camera_sources_start_only_in_the_graphical_session(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            binary = root / 'source'
            binary.write_bytes(b'g955n.camera.front\0g955n.camera.rear\0')
            with patch.object(hardware, 'arm64_elf', return_value=True), \
                 patch.object(hardware.subprocess, 'check_output', return_value='0.4.17-1ubuntu4.1'):
                hardware.install_camera_source(root, binary)
                hardware.install_camera_source(root, binary)
            unit_dir = root / 'etc/systemd/user'
            for face in ('front', 'rear'):
                link = unit_dir / 'graphical-session.target.wants' / f'g955n-camera-source@{face}.service'
                self.assertEqual(link.readlink(), Path('../g955n-camera-source@.service'))
            self.assertIn('PartOf=graphical-session.target',
                          (unit_dir / 'g955n-camera-source@.service').read_text())


if __name__ == '__main__':
    unittest.main()

"""A verified preflight must not proceed to the normal BOOT write path."""

import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import probe_kernel


class TestKernelPreflight(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.boot = self.root / 'test.img'
        self.boot.write_bytes(bytes(4096))
        self.boot.with_suffix('.json').write_text(json.dumps({
            'target': 'SM-G955N',
            'kernel_trial': True,
            'image_sha256': self.digest(self.boot.read_bytes()),
        }))
        self.bootloader = 'G955NKSU5DZE1'
        self.partitions = {}
        for name in ('BOOT', *probe_kernel.PROTECTED):
            data = name.encode() * 16
            (self.root / f'{name}.img').write_bytes(data)
            self.partitions[name] = {'bytes': len(data), 'sha256': self.digest(data)}
        (self.root / 'manifest.json').write_text(json.dumps({
            'verified': True,
            'model': 'SM-G955N',
            'bootloader': self.bootloader,
            'partitions': self.partitions,
        }))
        self.device_hashes = {name: info['sha256'] for name, info in self.partitions.items()}

    @staticmethod
    def digest(data):
        return hashlib.sha256(data).hexdigest()

    def adb_read(self, args, **kwargs):
        self.assertEqual(args[:4], ['adb', '-s', 'fixture', 'shell'])
        command = args[4]
        if command == 'id -u':
            return '0\n'
        if command == 'getprop ro.twrp.version':
            return '3.7.0\n'
        if command == 'getprop ro.bootloader':
            return self.bootloader + '\n'
        if command == 'blockdev --getsize64 ' + probe_kernel.BASE + 'BOOT':
            return '41943040\n'
        prefix = 'sha256sum ' + probe_kernel.BASE
        if command.startswith(prefix):
            return f'{self.device_hashes[command[len(prefix):]]}  partition\n'
        self.fail(f'Unexpected recovery command: {command}')

    def preflight(self):
        cmd = ['probe_kernel', '--serial', 'fixture', '--boot', str(self.boot),
               '--backup-dir', str(self.root), '--preflight-only']
        with patch.object(sys, 'argv', cmd),                 patch.object(probe_kernel, 'verify_boot'),                 patch.object(probe_kernel, 'verify_cam0_ownership'),                 patch.object(probe_kernel.subprocess, 'check_output', side_effect=self.adb_read),                 patch.object(probe_kernel.subprocess, 'run') as transfer,                 patch.object(probe_kernel, 'ROOT', self.root),                 patch('sys.stdout', new_callable=io.StringIO) as output:
            try:
                probe_kernel.main()
            finally:
                transfer.assert_not_called()
                self.assertFalse((self.root / 'artifacts').exists())
        return output.getvalue()

    def test_reports_success_without_transferring_anything(self):
        self.assertIn('BOOT preflight passed', self.preflight())

    def test_refuses_a_changed_protected_partition(self):
        self.device_hashes['EFS'] = '0' * 64
        with self.assertRaisesRegex(SystemExit, 'Unexpected current partition contents: EFS'):
            self.preflight()


if __name__ == '__main__':
    unittest.main()

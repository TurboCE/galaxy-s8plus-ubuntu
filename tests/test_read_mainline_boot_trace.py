"""Recover current initramfs and systemd evidence from SM-G955N pmsg."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from read_mainline_boot_trace import checkpoints, crash_summary


class TestBootCheckpoints(unittest.TestCase):
    def test_does_not_use_a_service_snapshot_from_a_previous_boot(self):
        data = (
            b'G955N BOOT STAGE initramfs uptime=1.92\n'
            b'G955N TRANSPORT SYSTEMD multi-user=active gdm=active ssh=active cpufreq=active\n'
            b'G955N BOOT STAGE initramfs uptime=1.83\n'
            b'G955N BOOT STAGE efs-mount-start uptime=6.51\n'
            b'G955N BOOT STOP Read-only EFS mount failed\n'
        )
        self.assertEqual(checkpoints(data), [
            'Last initramfs checkpoint: efs-mount-start at 6.51 s',
            'Initramfs stopped: Read-only EFS mount failed',
        ])

    def test_summarizes_a_wrapped_record_and_ignores_partial_lines(self):
        data = (
            b'partial-record\nG955N BOOT STAGE mounts-moved\n'
            b'G955N TRANSPORT SYSTEMD multi-user=active gdm=activating '
            b'ssh=active cpufreq=inactive\n'
            b'G955N TRANSPORT SYSTEMD multi-user=active'
        )
        self.assertEqual(checkpoints(data), [
            'Last initramfs checkpoint: mounts-moved',
            'Last Ubuntu service snapshot: multi-user=active gdm=activating ssh=active cpufreq=inactive',
        ])


    def test_detects_the_dpu1_panic_even_without_pmsg(self):
        raw = (
            b'Panic#1 Part1\nexyn/s-sysmmu 12910000.iOmmu: '
            b'12*60000.decon-handoff: [READ] PTW FAULT occurred at 0xcc6ac5c0\n'
            b'Kernel panic - not syncing: Unrecoverable System MMU Fault!\n'
        )
        self.assertEqual(crash_summary(raw), [
            'DPU1 System MMU page-table walk fault (READ) at 0xcc6ac5c0',
            'Kernel panic: unrecoverable System MMU fault',
        ])


if __name__ == '__main__':
    unittest.main()

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Reset the shared location hub after a GNSS engine exit, at most once per five minutes."""
import fcntl
import os
from pathlib import Path
import subprocess
import time

from run_probe import MODEL

HUB = 'g955n-location-hub-mainline.service'
COOLDOWN = 300


def recover(stamp, now):
    with stamp.with_name('lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            previous = int(stamp.read_text())
        except FileNotFoundError:
            previous = None
        if previous is not None and now - previous < COOLDOWN:
            print('GNSS hub recovery limited by the cooldown')
            return
        stamp.write_text(f'{now}\n')
        subprocess.run(['systemctl', '--no-block', 'try-restart', HUB], check=True, timeout=5)
        print('GNSS hub recovery requested')


if __name__ == '__main__':
    if os.geteuid() or b'SM-G955N' not in MODEL.read_bytes():
        raise SystemExit('Requires root on the SM-G955N')
    if (os.environ.get('MONITOR_EXIT_STATUS') != str(os.EX_TEMPFAIL) or
            not os.environ.get('MONITOR_UNIT', '').startswith('g955n-gnss-mainline@')):
        raise SystemExit(0)
    recover(Path(os.environ['RUNTIME_DIRECTORY']) / 'last-attempt', int(time.monotonic()))

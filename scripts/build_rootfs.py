#!/usr/bin/env python3
"""Container-only Ubuntu builder. No phone access; private firmware stays local."""
import argparse
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--volume')
    parser.add_argument('--mainline618', action='store_true',
                        help='Build a stock Ubuntu userspace for the Linux 6.18 board drivers')
    parser.add_argument('--mainline-modules', type=Path,
                        help='Include a reviewed SM-G955N 6.18 kernel release directory')
    parser.add_argument('--finalize-only', action='store_true')
    parser.add_argument('--sensor-daemon', type=Path,
                        help='Stage the reviewed AArch64 Samsung SSP SensorProxy executable')
    parser.add_argument('--ambient-power-daemon', type=Path,
                        help='Stage the reviewed AArch64 GNOME power daemon with ambient brightness ramping')
    parser.add_argument('--audio-build', type=Path,
                        help='Stage the reviewed scoped ALSA build directory for desktop speaker output')
    parser.add_argument('--gnss-client', type=Path,
                        help='Stage the reviewed AArch64 SM-G955N GNSS client and GeoClue configuration')
    parser.add_argument('--camera-firmware', type=Path,
                        help='Stage dual camera support using the phone’s verified C3 firmware')
    parser.add_argument('--camera-source', type=Path,
                        help='Stage the AArch64 PipeWire camera source built from this repository')
    parser.add_argument('--nfc-daemon', type=Path,
                        help='Stage the reviewed AArch64 Linux NFC daemon')
    args = parser.parse_args()
    if args.mainline618 and any((args.sensor_daemon, args.ambient_power_daemon,
                                args.audio_build)):
        parser.error('--mainline618 uses the stock Ubuntu hardware services')
    if args.nfc_daemon:
        if not args.mainline618:
            parser.error('--nfc-daemon requires --mainline618')
        args.nfc_daemon = args.nfc_daemon.resolve(strict=True)
        if not args.nfc_daemon.is_file():
            parser.error('--nfc-daemon must name a built NFC daemon')
    if args.mainline_modules and not args.mainline618:
        parser.error('--mainline-modules requires --mainline618')
    if args.camera_firmware:
        if not args.mainline_modules:
            parser.error('--camera-firmware requires --mainline618 and --mainline-modules')
        args.camera_firmware = args.camera_firmware.resolve(strict=True)
        if not args.camera_firmware.is_file():
            parser.error('--camera-firmware must name the verified C3 firmware file')
    if args.camera_source:
        if not args.camera_firmware:
            parser.error('--camera-source requires --camera-firmware')
        args.camera_source = args.camera_source.resolve(strict=True)
        if not args.camera_source.is_file():
            parser.error('--camera-source must name the built camera source executable')
    if args.mainline_modules:
        args.mainline_modules = args.mainline_modules.resolve(strict=True)
        if not re.fullmatch(r'6\.18\.\d+-g955n-[a-z0-9.-]+', args.mainline_modules.name):
            parser.error('--mainline-modules must name a SM-G955N 6.18 kernel release directory')
    if not args.volume:
        args.volume = ('g955n-mainline618-rootfs-build' if args.mainline618
                       else 'g955n-ubuntu-rootfs-build')
    if not re.fullmatch(r'g955n-[a-z0-9-]+', args.volume):
        raise SystemExit('Requires a dedicated g955n-* build volume')
    if subprocess.check_output(['docker', 'ps', '--filter', 'volume=' + args.volume, '--format', '{{.ID}}'], text=True).strip():
        raise SystemExit('Build volume is already in use; refusing concurrent mutation')
    builder = os.environ.get('G955N_BUILDER', 'g955n-ubuntu-builder:24.04')
    os.umask(0o077)
    output = ROOT / 'artifacts/rootfs'
    if args.mainline618:
        output /= 'mainline618'
    inputs = ROOT / 'artifacts/inputs'
    output.mkdir(parents=True, exist_ok=True)
    inputs.mkdir(parents=True, exist_ok=True)
    identity = ROOT / 'artifacts/g955n-local-ssh'
    if not identity.exists():
        subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', str(identity), '-C', 'g955n-ubuntu-local'], check=True)
    (inputs / 'ssh.pub').write_bytes(identity.with_suffix('.pub').read_bytes())
    profile = 'mainline618' if args.mainline618 else 'legacy'
    common = ['docker', 'run', '--rm', '--cpus', '3', '--memory', '4g',
              '-e', 'G955N_ROOTFS_PROFILE=' + profile,
              '-v', args.volume + ':/work', '-v', str(output) + ':/outputs']
    if args.camera_firmware:
        common += ['-e', 'G955N_ROOTFS_CAMERA=1']
    if args.nfc_daemon:
        common += ['-e', 'G955N_ROOTFS_NFC=1']
    subprocess.run(['docker', 'volume', 'create', args.volume], check=True, stdout=subprocess.DEVNULL)
    if not args.finalize_only:
        for name in ('firmware', 'wifi'):
            if not (ROOT / 'inventory/vendor' / name).is_dir():
                raise SystemExit('Extract own-device firmware before building')
        subprocess.run([*common, '--cap-add', 'SYS_ADMIN', '--security-opt', 'apparmor=unconfined',
                        '-v', str(inputs) + ':/inputs:ro',
                        '-v', str(ROOT / 'inventory/vendor') + ':/firmware:ro', builder,
                        'bash', '-c', (ROOT / 'image/build-rootfs.sh').read_text()], check=True)
    hardware_mounts = []
    if args.sensor_daemon:
        hardware_mounts += ['-v', str(args.sensor_daemon.resolve(strict=True)) + ':/adapters/sensor-proxy:ro']
    if args.ambient_power_daemon:
        hardware_mounts += ['-v', str(args.ambient_power_daemon.resolve(strict=True)) + ':/adapters/gsd-power:ro']
    if args.audio_build:
        hardware_mounts += ['-v', str(args.audio_build.resolve(strict=True)) + ':/adapters/audio:ro']
    if args.gnss_client:
        hardware_mounts += ['-v', str(args.gnss_client.resolve(strict=True)) + ':/adapters/gnss-client:ro']
    if args.mainline_modules:
        hardware_mounts += ['-v', f'{args.mainline_modules}:/adapters/modules/{args.mainline_modules.name}:ro']
    if args.camera_firmware:
        hardware_mounts += ['-v', f'{args.camera_firmware}:/adapters/camera-firmware:ro']
    if args.camera_source:
        hardware_mounts += ['-v', f'{args.camera_source}:/adapters/camera-source:ro']
    if args.nfc_daemon:
        hardware_mounts += ['-v', f'{args.nfc_daemon}:/adapters/neard:ro']
    subprocess.run([*common, '--network', 'none',
                    '-v', str(inputs) + ':/inputs:ro',
                    '-v', str(ROOT / 'image') + ':/source/image:ro',
                    '-v', str(ROOT / 'compat') + ':/source/compat:ro', *hardware_mounts, builder,
                    'bash', '-c', (ROOT / 'image/finalize-rootfs.sh').read_text()], check=True)


if __name__ == '__main__':
    main()

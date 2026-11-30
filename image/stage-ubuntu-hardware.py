#!/usr/bin/env python3
"""Stage opt-in G955N hardware adapters in an offline Ubuntu root filesystem."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parents[1]
AMBIENT = SOURCE / 'compat/ambient-brightness'
AUDIO = SOURCE / 'compat/pipewire'
CAMERA = SOURCE / 'compat/camera'
NFC = SOURCE / 'compat/nfc'
GNSS = SOURCE / 'compat/gnss'
SENSORS = SOURCE / 'compat/sensors'
SUSPEND = SOURCE / 'compat/suspend'
STOCK_SPA = Path('usr/lib/aarch64-linux-gnu/spa-0.2')
PRIVATE_SPA = Path('usr/local/lib/g955n/spa-0.2')
WIREPLUMBER = Path('etc/systemd/user/wireplumber.service')
C3_SHA256 = 'e87145a3ba903f3b509bf447c9e791906a8a2a65fe195cee63cca918e79f5212'


def digest(file):
    with file.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def arm64_elf(file):
    with file.open('rb') as stream:
        header = stream.read(20)
    return header[:6] == b'\x7fELF\x02\x01' and header[18:20] == b'\xb7\x00'


def stage(root, target, contents, mode=0o644):
    dest = root / target
    parent = dest.parent
    if not parent.resolve().is_relative_to(root):
        raise ValueError(f'Unsafe target parent: {parent}')
    parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=parent, delete=False) as output:
        name = Path(output.name)
        try:
            output.write(contents)
            os.fchmod(output.fileno(), mode)
            output.close()
            name.replace(dest)
        finally:
            name.unlink(missing_ok=True)


def install_sensors(root, daemon):
    binary = daemon.read_bytes()
    if not arm64_elf(daemon) or any(tag not in binary for tag in (b'samsung-ssp-accel', b'samsung-ssp-als')):
        raise ValueError('Expected the AArch64 Samsung SSP SensorProxy build')
    for input_file, target, mode in (
        (daemon, 'opt/g955n-sensors/libexec/iio-sensor-proxy', 0o755),
        (SENSORS / 'prepare-ssp.py', 'opt/g955n-sensors/prepare-ssp.py', 0o755),
        (SENSORS / 'recover-ssp-lease.py', 'opt/g955n-sensors/recover-ssp-lease.py', 0o755),
        (SOURCE / 'compat/light-calibration-probe.py', 'opt/g955n-sensors/light-calibration-probe.py', 0o755),
        (SENSORS / 'g955n-ssp.tmpfiles', 'etc/tmpfiles.d/g955n-ssp.conf', 0o644),
        (SENSORS / '99-g955n-sensors.rules', 'etc/udev/rules.d/99-g955n-sensors.rules', 0o644),
        (SENSORS / '90-g955n-ssp.conf', 'etc/systemd/system/iio-sensor-proxy.service.d/90-g955n-ssp.conf', 0o644),
    ):
        stage(root, target, input_file.read_bytes(), mode)


def install_ambient_power(root, daemon):
    binary = daemon.read_bytes()
    if not arm64_elf(daemon) or b'[gsd-power] ambient ramp' not in binary:
        raise ValueError('Expected the AArch64 ambient brightness power daemon')
    package = subprocess.check_output(
        ['dpkg-query', '--admindir=' + str(root / 'var/lib/dpkg'), '-W',
         '-f=${Version}', 'gnome-settings-daemon'], text=True)
    launcher = (AMBIENT / 'run-power.sh').read_bytes()
    if b'built_for=' + package.encode() + b'\n' not in launcher:
        raise ValueError('Ambient brightness daemon does not match the Ubuntu package')
    stage(root, 'opt/g955n-ambient-brightness/gsd-power', binary, 0o755)
    stage(root, 'opt/g955n-ambient-brightness/run-power.sh', launcher, 0o755)
    name = '60-g955n-ambient-brightness.conf'
    stage(root, 'etc/systemd/user/org.gnome.SettingsDaemon.Power.service.d/' + name,
          (AMBIENT / name).read_bytes())


def link(root, name, target):
    file = root / name
    if not file.parent.resolve().is_relative_to(root):
        raise ValueError(f'Unsafe link parent: {file.parent}')
    file.parent.mkdir(parents=True, exist_ok=True)
    if file.is_symlink() and file.readlink() == target:
        return
    file.symlink_to(target)


def install_gnss(root, client, *, mainline=False):
    binary = client.read_bytes()
    if not arm64_elf(client) or any(tag not in binary for tag in (
            b'/vendor/lib64/hw/gps.default.so', b'GPS XTRA injection result', b'--serve')):
        raise ValueError('Expected the reviewed AArch64 SM-G955N GNSS client')
    if not any(line.startswith('geoclue:') for line in (root / 'etc/group').read_text().splitlines()):
        raise ValueError('Install geoclue-2.0 in the Ubuntu rootfs before staging GNSS')
    socket = 'g955n-gnss-mainline' if mainline else 'g955n-gnss'
    units = [socket + '.socket', socket + '@.service', 'g955n-gnss-assist.service']
    helpers = ['serve.py', 'assistance.py', 'lto.py', 'run-probe.py']
    if mainline:
        helpers.extend(('serve-mainline.py', 'recover-mainline.py'))
        units.extend(('g955n-gnss-lto-mainline.service', 'g955n-gnss-recover-mainline@.service'))
    else:
        units.extend(('g955n-gnss-bsp.service', 'g955n-gnss-lto.service'))
    library = Path('usr/local/lib/g955n-gnss')
    stage(root, library / 'hal-probe', binary, 0o755)
    for name in helpers:
        target = 'run_probe.py' if name == 'run-probe.py' else name
        stage(root, library / target, (GNSS / name).read_bytes())
    for name in units:
        stage(root, Path('etc/systemd/system') / name, (GNSS / name).read_bytes())
    name = '80-g955n-location.conf'
    stage(root, Path('etc/geoclue/conf.d') / name, (GNSS / name).read_bytes())
    link(root, f'etc/systemd/system/sockets.target.wants/{socket}.socket',
         Path(f'../{socket}.socket'))


def install_audio(root, build):
    guards = {
        'usr/local/libexec/g955n-wireplumber': 'g955n-wireplumber',
        'etc/systemd/user/wireplumber.service.d/10-g955n-validated-plugin.conf': '10-g955n-validated-plugin.conf',
        'etc/systemd/user/pipewire.service.d/10-g955n-validated-plugin.conf': '10-g955n-validated-core.conf',
    }
    if any((root / dest).read_bytes() != (AUDIO / name).read_bytes()
           for dest, name in guards.items()):
        raise ValueError('Both audio services require the reviewed startup guard')
    mask = root / WIREPLUMBER
    if not mask.is_symlink() or mask.readlink() != Path('/dev/null'):
        raise ValueError('Expected the existing WirePlumber mask')
    record_file = build / 'build.json'
    record = json.loads(record_file.read_text())
    binary = build / 'libspa-alsa.so'
    stock_plugin = root / STOCK_SPA / 'alsa/libspa-alsa.so'
    scope = AUDIO / 'patches/0002-g955n-pcm-open-scope.patch'
    package = subprocess.check_output(
        ['dpkg-query', '--admindir=' + str(root / 'var/lib/dpkg'), '-W',
         '-f=${Version}', 'libspa-0.2-modules'], text=True)
    if (record.get('ubuntu_source_version') != package
            or record.get('hardware_open_scope') != 'g955n-rdma0-wdma1-ucm-v3'
            or record.get('feature') != 'api.acp.disable-pro-audio'
            or record.get('exported_symbol_abi_matches') is not True
            or record.get('scope_patch_sha256') != digest(scope)
            or record.get('original_plugin_sha256') != digest(stock_plugin)
            or record.get('candidate_sha256') != digest(binary)
            or not arm64_elf(binary)):
        raise ValueError('Scoped ALSA adapter does not match the reviewed Ubuntu image')
    stage(root, PRIVATE_SPA / 'alsa/libspa-alsa.so', binary.read_bytes())
    for family in (root / STOCK_SPA).iterdir():
        if family.name != 'alsa' and family.is_dir():
            link(root, PRIVATE_SPA / family.name, Path('/') / STOCK_SPA / family.name)
    stage(root, 'etc/wireplumber/main.lua.d/52-g955n-ucm-only.lua',
          (AUDIO / '52-g955n-ucm-only.lua').read_bytes())
    stage(root, 'usr/share/alsa-card-profile/mixer/profile-sets/g955n-ucm-only.conf',
          (AUDIO / 'g955n-ucm-only.conf').read_bytes())
    link(root, 'usr/share/alsa/ucm2/conf.d/Exynos8895-Made/Exynos8895-Madera.conf',
         Path('../../Samsung/SM-G955N/SM-G955N.conf'))
    manifest = subprocess.check_output(
        ['python3', str(AUDIO / 'create-install-manifest.py'), '--stage-root', str(root),
         '--build-record', str(record_file)])
    stage(root, 'usr/local/share/g955n/pipewire-plugin.json', manifest)
    stage(root, 'etc/systemd/user/wireplumber.service.d/20-g955n-desktop-user.conf',
          b'[Unit]\nConditionUser=ubuntu\n')
    mask.unlink()


def install_mainline618(root):
    for path in (
        root / WIREPLUMBER,
        root / 'etc/systemd/user/wireplumber.service.d/10-g955n-validated-plugin.conf',
        root / 'etc/systemd/user/pipewire.service.d/10-g955n-validated-plugin.conf',
    ):
        if path.exists() or path.is_symlink():
            raise ValueError('The mainline profile requires stock PipeWire and WirePlumber')
    for package_file in ('usr/bin/wpctl', 'usr/bin/zenity'):
        if not (root / package_file).is_file():
            raise ValueError(f'Missing mainline package file: {package_file}')

    firmware_dir = Path('usr/lib/firmware/brcm')
    wifi_source = root / 'system/etc/wifi'
    nvram = wifi_source / 'nvram.txt_r02j_b0'
    bluetooth = root / 'usr/lib/firmware/samsung/g955n/bcm4361B0_semco.hcd'
    # The r02j NVRAM and Semco E32 patch are the pair verified on R97.
    if (digest(nvram) != '56c7c64290132add7720ce98a0e0ee55a73452c6f41fba5c23d3eea3b2cc5a49'
            or digest(bluetooth) != '343fb252959cf643dde61e16967aaeea82012301b5033262cb3547a8736d5a92'):
        raise ValueError('The mainline profile requires the verified r02j firmware pair')
    for source_file, name in (
        (wifi_source / 'bcmdhd_sta.bin_b0', 'brcmfmac4361b0-pcie.bin'),
        (nvram, 'brcmfmac4361b0-pcie.txt'),
        (wifi_source / 'bcmdhd_clm.blob', 'brcmfmac4361b0-pcie.clm_blob'),
        (bluetooth, 'BCM.samsung,dream2lteks.hcd'),
    ):
        stage(root, firmware_dir / name, source_file.read_bytes())
        if name.startswith('brcmfmac4361b0-pcie.'):
            prefix, extension = name.rsplit('.', 1)
            link(root, firmware_dir / f'{prefix}.samsung,dream2lteks.{extension}', Path(name))

    unit_dir = Path('etc/systemd/system')
    for source_file, target, mode in (
        (SOURCE / 'compat/g955n-mainline-speaker.service', unit_dir / 'g955n-mainline-speaker.service', 0o644),
        (SUSPEND / 'g955n-power-key.service', unit_dir / 'g955n-power-key.service', 0o644),
        (SUSPEND / 'g955n-power-key.py', 'usr/local/lib/g955n/g955n-power-key.py', 0o755),
        (SUSPEND / '60-g955n-wake-report', 'usr/lib/systemd/system-sleep/60-g955n-wake-report', 0o755),
        (SUSPEND / '60-g955n-suspend-to-idle.conf', 'etc/systemd/sleep.conf.d/60-g955n-suspend-to-idle.conf', 0o644),
        (GNSS / '70-g955n-network-location.conf', 'etc/geoclue/conf.d/70-g955n-network-location.conf', 0o644),
    ):
        stage(root, target, source_file.read_bytes(), mode)

    suspend_conditions = (
        b'[Unit]\nConditionKernelCommandLine=g955n.desktop_suspend=1\n'
        b'ConditionPathExists=/sys/bus/platform/devices/12860000.decon-handoff/drm\n'
    )
    for unit in ('g955n-power-key.service', 'systemd-suspend.service'):
        stage(root, unit_dir / (unit + '.d') / '50-g955n-mainline-suspend.conf',
              suspend_conditions)
    for db in ('local.d', 'gdm.d'):
        stage(root, Path('etc/dconf/db') / db / '60-g955n-manual-suspend',
              (SUSPEND / '60-g955n-manual-suspend').read_bytes())
    for unit in ('sleep.target', 'suspend.target'):
        mask = root / unit_dir / unit
        if mask.is_symlink() and mask.readlink() == Path('/dev/null'):
            mask.unlink()
    link(root, unit_dir / 'graphical.target.wants/g955n-power-key.service',
         Path('../g955n-power-key.service'))
    link(root, unit_dir / 'multi-user.target.wants/g955n-mainline-speaker.service',
         Path('../g955n-mainline-speaker.service'))


def install_mainline_modules(root, source):
    release = source.name
    if not re.fullmatch(r'6\.18\.\d+-g955n-[a-z0-9.-]+', release):
        raise ValueError('Expected a SM-G955N 6.18 kernel release directory')
    if not (source / 'modules.order').is_file():
        raise ValueError('Kernel release directory is missing modules.order')
    if any(path.is_symlink() and path.relative_to(source) not in (Path('build'), Path('source'))
           for path in source.rglob('*')):
        raise ValueError('Kernel module files must be local to the release directory')
    modules = Path('usr/lib/modules')
    destination = root / modules / release
    if destination.is_symlink() or not destination.parent.resolve().is_relative_to(root):
        raise ValueError('Unsafe target kernel module directory')
    destination.parent.mkdir(parents=True, exist_ok=True)
    required = (
        'kernel/drivers/gpu/drm/tiny/g955n-decon-handoff.ko',
        'kernel/sound/soc/samsung/g955n-abox-speaker.ko',
    )
    with tempfile.TemporaryDirectory(dir=destination.parent) as temporary:
        candidate = Path(temporary) / release
        shutil.copytree(source, candidate, ignore=shutil.ignore_patterns('build', 'source'))
        for name in required:
            result = subprocess.check_output(
                ['chroot', str(root), '/usr/sbin/modinfo', '-F', 'vermagic',
                 '/' + str((candidate / name).relative_to(root))], text=True)
            if result.split(maxsplit=1)[:1] != [release]:
                raise ValueError(f'Kernel module release mismatch: {name}')
        if destination.exists():
            if not (destination / 'modules.order').is_file():
                raise ValueError(f'Existing module tree is incomplete: {release}')
            files = set(path.relative_to(candidate) for path in candidate.rglob('*.ko'))
            installed = set(path.relative_to(destination) for path in destination.rglob('*.ko'))
            if files != installed or any(digest(candidate / name) != digest(destination / name)
                                         for name in files):
                raise ValueError(f'Existing modules differ for kernel release {release}')
        else:
            candidate.rename(destination)
    subprocess.run(['chroot', str(root), '/usr/sbin/depmod', release], check=True, umask=0o022)
    if any(destination.rglob('g955n-dsim-backlight.ko')):
        modinfo = ['chroot', str(root), '/usr/sbin/modinfo', '-k', release]
        module = 'g955n-dsim-backlight'
        vermagic = subprocess.check_output([*modinfo, '-F', 'vermagic', module], text=True)
        parameters = subprocess.check_output([*modinfo, '-F', 'parm', module], text=True)
        modes = {line.split(':', 1)[0] for line in parameters.splitlines()}
        if vermagic.split(maxsplit=1)[:1] != [release] or not {
                'read_calibration', 'enable_backlight'} <= modes:
            raise ValueError('Expected the matching SM-G955N OLED backlight module')
        subprocess.run(['chroot', str(root), '/usr/sbin/modprobe', '--show-depends',
                        '--set-version', release, module], check=True)
        service = 'g955n-panel-backlight.service'
        stage(root, 'etc/systemd/system/' + service,
              (SOURCE / 'compat/display/dsim' / service).read_bytes())
        link(root, 'etc/systemd/system/graphical.target.wants/' + service, Path('..') / service)


def install_mainline_camera(root, release, firmware):
    with firmware.open('rb') as stream:
        blob = stream.read(228945)
    if len(blob) != 228944 or hashlib.sha256(blob).hexdigest() != C3_SHA256:
        raise ValueError('Expected the verified stock SM-G955N C3 camera firmware')

    def modinfo(module, field):
        return subprocess.check_output(
            ['chroot', str(root), '/usr/sbin/modinfo', '-k', release, '-F', field, module],
            text=True).strip()

    for module in ('g955n-csis1-link-test', 'g955n-s5k3h1-readback', 'g955n-s5k2l2-readback',
                   'g955n-cam0-clock', 'g955n-s2mpb02-torch', 'spi-s3c64xx', 'videobuf2-vmalloc'):
        if modinfo(module, 'vermagic').split(maxsplit=1)[:1] != [release]:
            raise ValueError(f'Camera module release mismatch: {module}')
    receiver = 'g955n-csis1-link-test'
    if ('videobuf2-vmalloc' not in modinfo(receiver, 'depends').split(',') or
            not any(field.startswith('video:') for field in modinfo(receiver, 'parm').splitlines())):
        raise ValueError('Expected the streaming V4L2 camera receiver build')
    for sensor in ('g955n-s5k3h1-readback', 'g955n-s5k2l2-readback'):
        if 'v4l2-async' not in modinfo(sensor, 'depends').split(','):
            raise ValueError(f'Expected the V4L2 sensor module: {sensor}')
    if 'samsung,exynos8895-camera-spi' not in modinfo('spi-s3c64xx', 'alias'):
        raise ValueError('Expected the SM-G955N C3 SPI driver')
    for module, feature in (
        ('g955n-s5k2l2-readback', 'samsung/companion_fw_2l2_3h1.bin'),
        ('g955n-s2mpb02-torch', 'camera-rear-comp-avdd-1v8'),
    ):
        result = subprocess.run(['chroot', str(root), '/usr/bin/grep', '-aFq', '--',
                                 feature, modinfo(module, 'filename')])
        if result.returncode:
            raise ValueError(f'Expected rear camera support in {module}: {feature}')

    for element in ('v4l2src', 'bayer2rgb', 'videoconvert', 'waylandsink'):
        subprocess.run(['chroot', str(root), '/usr/bin/gst-inspect-1.0', '--exists', element],
                       check=True)

    stage(root, 'usr/lib/firmware/samsung/companion_fw_2l2_3h1.bin', blob)
    stage(root, 'usr/local/bin/g955n-camera-preview', (CAMERA / 'g955n-camera-preview').read_bytes(), 0o755)
    for name in ('g955n-camera-preview.desktop', 'g955n-rear-camera-preview.desktop'):
        stage(root, 'usr/local/share/applications/' + name, (CAMERA / name).read_bytes())
    service = 'g955n-csis1-video.service'
    stage(root, 'etc/systemd/system/' + service, (CAMERA / service).read_bytes())
    link(root, 'etc/systemd/system/multi-user.target.wants/' + service, Path('..') / service)
    v4l_mask = root / 'etc/udev/rules.d/60-persistent-v4l.rules'
    if (v4l_mask.parent.resolve().is_relative_to(root) and
            v4l_mask.is_symlink() and v4l_mask.readlink() == Path('/dev/null')):
        v4l_mask.unlink()


def install_camera_source(root, binary):
    contents = binary.read_bytes()
    if not arm64_elf(binary) or any(name not in contents for name in (
            b'g955n.camera.front', b'g955n.camera.rear')):
        raise ValueError('Expected the AArch64 SM-G955N PipeWire camera source')
    wireplumber = subprocess.check_output(
        ['chroot', str(root), '/usr/bin/dpkg-query', '-W', '-f=${Version}', 'wireplumber'],
        text=True)
    if not wireplumber.startswith('0.4.'):
        raise ValueError('This camera source configuration requires WirePlumber 0.4')
    stage(root, 'usr/local/libexec/g955n-camera-source', contents, 0o755)
    service = 'g955n-camera-source@.service'
    stage(root, 'etc/systemd/user/' + service, (CAMERA / service).read_bytes())
    rules = '60-g955n-camera.lua'
    stage(root, 'etc/wireplumber/main.lua.d/' + rules, (CAMERA / rules).read_bytes())
    for face in ('front', 'rear'):
        link(root, f'etc/systemd/user/graphical-session.target.wants/g955n-camera-source@{face}.service',
             Path('..') / service)


def install_mainline_nfc(root, daemon):
    binary = daemon.read_bytes()
    if not arm64_elf(daemon) or any(tag not in binary for tag in (
            b'org.neard.Adapter', b'StartPollLoop')):
        raise ValueError('Expected the AArch64 Linux NFC daemon')
    with tempfile.TemporaryDirectory(dir=root) as temporary:
        candidate = Path(temporary) / 'neard'
        candidate.write_bytes(binary)
        candidate.chmod(0o755)
        version = subprocess.check_output(
            ['chroot', str(root), '/' + str(candidate.relative_to(root)), '--version'], text=True)
        if version.strip() != '0.20':
            raise ValueError('Expected the reviewed neard 0.20 release')
    stage(root, 'usr/local/libexec/neard', binary, 0o755)
    for name, destination in (
        ('g955n-neard.service', 'etc/systemd/system/g955n-neard.service'),
        ('org.neard.service', 'usr/share/dbus-1/system-services/org.neard.service'),
        ('org.neard.conf', 'etc/dbus-1/system.d/org.neard.conf'),
        ('neard-main.conf', 'etc/neard/main.conf'),
    ):
        stage(root, destination, (NFC / name).read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rootfs', required=True, type=Path)
    parser.add_argument('--sensor-daemon', type=Path)
    parser.add_argument('--audio-build', type=Path)
    parser.add_argument('--ambient-power-daemon', type=Path)
    parser.add_argument('--gnss-client', type=Path)
    parser.add_argument('--mainline618', action='store_true')
    parser.add_argument('--mainline-modules', type=Path)
    parser.add_argument('--camera-firmware', type=Path)
    parser.add_argument('--camera-source', type=Path)
    parser.add_argument('--nfc-daemon', type=Path)
    args = parser.parse_args()
    root = args.rootfs.resolve(strict=True)
    if root == Path('/') or (root / 'etc/hostname').read_text().strip() != 'g955n-ubuntu':
        parser.error('requires the offline SM-G955N Ubuntu rootfs')
    if args.camera_firmware and not (args.mainline618 and args.mainline_modules):
        parser.error('--camera-firmware requires --mainline618 and --mainline-modules')
    if args.camera_source and not args.camera_firmware:
        parser.error('--camera-source requires --camera-firmware')
    if args.nfc_daemon and not args.mainline618:
        parser.error('--nfc-daemon requires --mainline618')
    if args.mainline618:
        if any((args.sensor_daemon, args.ambient_power_daemon, args.audio_build)):
            parser.error('--mainline618 cannot be combined with downstream adapters')
        install_mainline618(root)
        if args.gnss_client:
            install_gnss(root, args.gnss_client, mainline=True)
        if args.mainline_modules:
            install_mainline_modules(root, args.mainline_modules)
        if args.camera_firmware:
            install_mainline_camera(root, args.mainline_modules.name, args.camera_firmware)
        if args.camera_source:
            install_camera_source(root, args.camera_source)
        if args.nfc_daemon:
            install_mainline_nfc(root, args.nfc_daemon)
        return
    if args.mainline_modules:
        parser.error('--mainline-modules requires --mainline618')
    if args.sensor_daemon:
        install_sensors(root, args.sensor_daemon)
    if args.ambient_power_daemon:
        install_ambient_power(root, args.ambient_power_daemon)
    if args.audio_build:
        install_audio(root, args.audio_build)
    if args.gnss_client:
        install_gnss(root, args.gnss_client)


if __name__ == '__main__':
    main()

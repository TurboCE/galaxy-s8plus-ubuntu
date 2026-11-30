#!/usr/bin/env python3
"""Read the SM-G955N mainline boot trace from a verified TWRP connection."""

import argparse
import os
from pathlib import Path
import re
import subprocess


TRACE_HEADER = b"G955N61\n"
STAGES = {
    b"LOADER1\n": "uniLoader relocation entry",
    b"LOADER2\n": "uniLoader C entry",
    b"SOC-OK!\n": "board initialization returned",
    b"FB-NEXT\n": "framebuffer probe about to start",
    b"FDT-OK!\n": "device tree prepared",
    b"HANDOFF\n": "kernel handoff",
    b"LINUX!!\n": "ARM64 kernel entry",
}
PSTORE = "/sys/fs/pstore"
PMSG_CAPACITY = 16 * 1024


def stages(data):
    results = []
    _, header, records = data.rpartition(TRACE_HEADER)
    if header:
        for offset in range(0, len(records), 8):
            name = STAGES.get(records[offset : offset + 8])
            if not name:
                break
            results.append(name)
    if re.search(rb"\bLinux version 6\.18(?:\b|[-.])", data):
        results.append("Linux 6.18 console")
    if b"SM-G955N INITRAMFS OK" in data or b"SM-G955N UFS INIT" in data:
        results.append("Linux 6.18 initramfs")
    if b"g955n-ufs: UFS USERDATA found" in data:
        results.append("embedded UFS USERDATA detected")
    if b"SM-G955N UFS UBUNTU ROOT OK (read-only)" in data:
        results.append("installed Ubuntu root verified read-only")
    return results



def checkpoints(data):
    """Summarize the end of the most recent boot retained in pmsg."""
    start = data.rfind(b"G955N BOOT STAGE initramfs ")
    if start >= 0:
        data = data[start:]

    checkpoint = re.findall(rb"G955N BOOT STAGE ([a-z0-9-]+)(?: uptime=([0-9.]+))?\n", data)
    stopped = re.findall(rb"G955N BOOT STOP ([ -~]{1,160})\n", data)
    units = re.findall(rb"G955N TRANSPORT SYSTEMD (multi-user=[a-z-]+ gdm=[a-z-]+ "
                       rb"ssh=[a-z-]+ cpufreq=[a-z-]+)\n", data)
    lines = []
    if checkpoint:
        stage, uptime = checkpoint[-1]
        label = stage.decode("ascii")
        if uptime:
            label += f" at {uptime.decode('ascii')} s"
        lines.append(f"Last initramfs checkpoint: {label}")
    if stopped:
        lines.append(f"Initramfs stopped: {stopped[-1].decode('ascii')}")
    if units:
        lines.append(f"Last Ubuntu service snapshot: {units[-1].decode('ascii')}")
    return lines


def verify_recovery(adb):
    subprocess.run(
        adb + ["shell", 'test "$(id -u)" = 0 && test -n "$(getprop ro.twrp.version)" '
               '&& getprop ro.bootloader | grep -q "^G955N"'],
        capture_output=True, check=True, timeout=10,
    )


def read_record(adb, name):
    path = f"{PSTORE}/{name}"
    probe = subprocess.run(
        adb + ["shell", f"test -r {path}"],
        capture_output=True, timeout=10,
    )
    if probe.returncode == 1:
        return None
    probe.check_returncode()
    data = subprocess.run(
        adb + ["exec-out", "head", "-c", str(PMSG_CAPACITY + 1), path],
        capture_output=True, check=True, timeout=10,
    ).stdout
    if len(data) > PMSG_CAPACITY:
        raise ValueError("Recovery record exceeds the verified SM-G955N capacity")
    return data


def crash_summary(data):
    fault = re.search(rb"12910000[^\n]{0,120}\[(READ|WRITE)\] PTW FAULT "
                      rb"occurred at (0x[0-9a-f]+)", data, re.IGNORECASE)
    lines = []
    if fault:
        action, address = [value.decode("ascii") for value in fault.groups()]
        lines.append(f"DPU1 System MMU page-table walk fault ({action}) at {address}")
    if b"Kernel panic - not syncing: Unrecoverable System MMU Fault!" in data:
        lines.append("Kernel panic: unrecoverable System MMU fault")
    return lines


def save_record(path, data):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "wb") as output:
        output.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", default="adb")
    parser.add_argument("--serial", required=True)
    parser.add_argument("--save", type=Path, help="save raw recovery output to a new private file")
    parser.add_argument("--save-crash", type=Path, help="save the separate kernel crash record")
    args = parser.parse_args()
    adb = [args.adb, "-s", args.serial]
    try:
        verify_recovery(adb)
        data = read_record(adb, "pmsg-ramoops-0")
        crash = read_record(adb, "dmesg-ramoops-0") if args.save_crash else None
    except (OSError, ValueError, subprocess.SubprocessError):
        raise SystemExit("Could not read pstore from the verified SM-G955N TWRP device")

    if crash is not None:
        save_record(args.save_crash, crash)
        print(f"Recovered {len(crash)} bytes of kernel crash data")
        for message in crash_summary(crash):
            print(message)

    if data is None:
        print("TWRP has no readable previous-boot pmsg record")
        return
    if args.save:
        save_record(args.save, data)
    found = stages(data)
    last = checkpoints(data)
    if found:
        print(" → ".join(found))
    for message in last:
        print(message)
    if not found and not last:
        print("Recovery pmsg has no SM-G955N 6.18 stage markers")


if __name__ == "__main__":
    main()

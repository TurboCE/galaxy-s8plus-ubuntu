#!/usr/bin/env python3
"""Extract the Samsung S5K2L2 Set B cold global and 2016x1512 mode."""
import argparse
from pathlib import Path
import re


def decode(source, symbol):
    match = re.search(r"\b" + re.escape(symbol) + r"\[\]\s*=\s*\{(.*?)\};", source, re.S)
    if not match:
        raise ValueError(f"missing {symbol}")
    fields = match[1].replace(",", " ").split()
    if len(fields) % 3:
        raise ValueError(f"incomplete entries in {symbol}")
    writes = []
    burst = None
    for opcode, value, length in zip(fields[::3], fields[1::3], fields[2::3], strict=True):
        value = int(value, 0)
        length = int(length, 0)
        if opcode == "I2C_MODE_BURST_DATA":
            if burst is None or length != 2:
                raise ValueError("unexpected burst data")
            burst.extend(value.to_bytes(2, "big"))
            continue
        if burst is not None:
            if len(burst) <= 2:
                raise ValueError("empty burst")
            writes.append((bytes(burst), 0))
            burst = None
        if opcode == "I2C_MODE_BURST_ADDR":
            if length != 2:
                raise ValueError("unexpected burst register width")
            burst = bytearray(value.to_bytes(2, "big"))
        elif opcode == "I2C_MODE_DELAY":
            if length or not 0 < value <= 65535:
                raise ValueError("invalid delay")
            writes.append((b"", value))
        else:
            if length not in (1, 2):
                raise ValueError("invalid register width")
            writes.append((int(opcode, 0).to_bytes(2, "big") + value.to_bytes(length, "big"), 0))
    if burst is not None:
        if len(burst) <= 2:
            raise ValueError("empty burst")
        writes.append((bytes(burst), 0))
    return writes


def emit(name, writes):
    lines = [f"static const struct g955n_s5k2l2_write {name}[] = {{"]
    for data, delay in writes:
        if delay:
            lines.append(f"\t{{ .delay_us = {delay} }},")
            continue
        lines.append("\t{ .data = (const u8[]) {")
        for off in range(0, len(data), 12):
            lines.append("\t\t" + ", ".join(f"0x{b:02x}" for b in data[off:off + 12]) + ",")
        lines.append(f"\t  }}, .len = {len(data)} }},")
    lines.append("};")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("setfile", type=Path)
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", args.setfile.read_text(), flags=re.S)
    intro = (
        "// SPDX-License-Identifier: GPL-2.0-only\n"
        "/* Copyright (c) 2011 Samsung Electronics Co., Ltd.\n"
        " * Generated from fimc-is-cis-2l2-setB.h. Do not edit.\n */\n"
    )
    suffixes = (("s5k2l2_global", "Global"), ("s5k2l2_mode", "2016x1512_30fps"))
    body = "\n\n".join(emit(name, decode(source, "sensor_2l2_setfile_B_" + key)) for name, key in suffixes)
    args.header.write_text(intro + "\n" + body + "\n")


if __name__ == "__main__":
    main()

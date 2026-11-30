#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu

if [ "$#" -ne 1 ]; then
    printf 'Usage: %s OUTPUT_FILE\n' "$0" >&2
    exit 2
fi

source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
libraries='libpipewire-0.3 gstreamer-app-1.0 gstreamer-video-1.0'
compiler_flags=$(pkg-config --cflags $libraries)
linker_flags=$(pkg-config --libs $libraries)
${CC:-cc} -std=gnu11 -O2 -Wall -Wextra $compiler_flags \
    "$source_dir/g955n-camera-source.c" -o "$1" $linker_flags

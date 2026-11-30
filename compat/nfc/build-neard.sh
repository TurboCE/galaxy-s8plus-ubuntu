#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu

if [ "$#" -ne 2 ]; then
    printf 'Usage: %s NEARD_SOURCE OUTPUT_FILE\n' "$0" >&2
    exit 2
fi

command -v make >/dev/null

source_dir=$(realpath "$1")
output=$(realpath -m "$2")
revision=7118668bc92fe15a8ff5e4067abd5e1622524f03
test "$(git -C "$source_dir" rev-parse HEAD)" = "$revision"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
git clone --quiet --no-hardlinks --no-checkout -- "$source_dir" "$build"
git -C "$build" checkout --quiet --detach "$revision"
cd "$build"
./bootstrap
./configure --prefix=/usr/local --sysconfdir=/etc --disable-systemd --disable-p2p --disable-ese
make -j "${G955N_BUILD_JOBS:-3}"
make check
install -m 0755 src/neard "$output"

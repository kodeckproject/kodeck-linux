#!/bin/bash
set -euo pipefail
# Run in the existing Waiti Linux build container, after the toolchain is built.
repo=${1:-/work/Linux-on-esp32-S3}
out=${2:-/work/workspace-video}
b="$repo/new-files/board/espressif/esp32s3"
base=/work/refs/esp32-linux-build/build
host="$base/build-buildroot-esp32s3_devkit_c1_16m/host"
cc="$host/bin/xtensa-esp32s3-linux-uclibcfdpic-gcc"
export XTENSA_GNU_CONFIG="$base/xtensa-dynconfig/esp32s3.so"
strip="$base/crosstool-NG/builds/xtensa-esp32s3-linux-uclibcfdpic/bin/xtensa-esp32s3-linux-uclibcfdpic-strip"
mkdir -p "$out"
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$b/kodeck-workspace.c" -o "$out/host"
"$out/host" --selftest
"$out/host" --pty-test
for prog in kodeck-workspace kodeck-wifiscan kodeck-pty-child; do
  stack=16384
  [ "$prog" = kodeck-workspace ] && stack=32768
  "$cc" -std=gnu11 -Os -Wall -Wextra -mfdpic -mauto-litpools -ffunction-sections -fdata-sections -Wl,--gc-sections,-z,stack-size=$stack "$b/$prog.c" -o "$out/$prog"
  "$strip" --strip-unneeded "$out/$prog"
done
cp "$b/S99kodeck-workspace" "$out/"
chmod 755 "$out/S99kodeck-workspace"
sha256sum "$out"/kodeck-* "$out/S99kodeck-workspace"


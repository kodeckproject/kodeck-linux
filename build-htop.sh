#!/bin/bash
set -euo pipefail
out=/work/htop-build
cd "$out/htop-3.3.0"
python3 - <<'PY'
from pathlib import Path
import difflib
patch=[]
for f in ('TraceScreen.c','OpenFilesScreen.c','linux/SystemdMeter.c'):
 p=Path(f); old=p.read_text()
 if 'Kodeck NOMMU: no fork' in old: continue
 needle='pid_t child = fork();'
 assert old.count(needle)==1
 new=old.replace(needle,'/* Kodeck NOMMU: no fork; optional helper unavailable. */\n   errno = ENOSYS;\n   pid_t child = -1;')
 if '#include <errno.h>' not in old: new=new.replace('#include "config.h"', '#include <errno.h>\n#include "config.h"', 1)
 p.write_text(new)
 patch.extend(difflib.unified_diff(old.splitlines(True),new.splitlines(True),'a/'+f,'b/'+f))
if patch:Path('../kodeck-nommu.patch').write_text(''.join(patch))
PY
base=/work/refs/esp32-linux-build/build
host="$base/build-buildroot-esp32s3_devkit_c1_16m/host"
staging="$host/xtensa-buildroot-linux-uclibc/sysroot"
export XTENSA_GNU_CONFIG="$base/xtensa-dynconfig/esp32s3.so"
export CC="$host/bin/xtensa-esp32s3-linux-uclibcfdpic-gcc"
export AR="$host/bin/xtensa-esp32s3-linux-uclibcfdpic-ar" RANLIB="$host/bin/xtensa-esp32s3-linux-uclibcfdpic-ranlib"
export PKG_CONFIG="$host/bin/pkg-config" PKG_CONFIG_SYSROOT_DIR="$staging" PKG_CONFIG_LIBDIR="$staging/usr/lib/pkgconfig:$staging/usr/share/pkgconfig"
export HTOP_NCURSES_CONFIG_SCRIPT="$staging/usr/bin/ncurses6-config"
export CFLAGS='-Os -mfdpic -mauto-litpools -ffunction-sections -fdata-sections'
export LDFLAGS='-Wl,--gc-sections,-z,stack-size=131072'
export ac_cv_prog_cc_c99=-std=gnu99
./configure --host=xtensa-buildroot-linux-uclibc --build="$(gcc -dumpmachine)" --prefix=/usr --disable-static --disable-unicode --disable-affinity --disable-hwloc --disable-capabilities --disable-sensors
make -j4
mkdir -p "$out/output"
cp htop "$out/output/htop"
"$host/bin/xtensa-esp32s3-linux-uclibcfdpic-strip" --strip-unneeded "$out/output/htop"
file "$out/output/htop"
"$host/bin/xtensa-esp32s3-linux-uclibcfdpic-readelf" -d "$out/output/htop" | grep NEEDED
ls -l "$out/output/htop"
sha256sum "$out/output/htop"
cp COPYING "$out/output/"
cp "$out/kodeck-nommu.patch" "$out/output/"

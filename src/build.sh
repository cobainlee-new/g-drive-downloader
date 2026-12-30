#!/bin/bash
# Builds gdrive inside ghcr.io/autobleem2/autobleem-build:
#   docker run --rm -v "<mods/g-drive-downloader>:/work" ghcr.io/autobleem2/autobleem-build:latest bash /work/src/build.sh
# out/gdrive the console's, out/gdrive-host for this machine (only to try it: test/run_test.sh). Both at once; "psc" or "host" for one.
set -euo pipefail
mkdir -p /work/out /tmp/src/sqlite
cp -u -p /work/src/*.* /tmp/src/; cp -u -p /work/src/sqlite/* /tmp/src/sqlite/	# the mounted folder is slow
cd /tmp/src
OBJ=${OBJ:-/tmp}	# the objects: in a container that is kept, only what changed is compiled again
P=/opt/psc/bin/armv8-sony-linux-gnueabihf
C="-Wall -Wno-psabi -Wno-format-truncation -D_FILE_OFFSET_BITS=64 -D_LARGEFILE64_SOURCE"
CS="ui common settings main games preview pictures covers overlays cards card"
CPPS="drive drivegames drivefiles usbgames coversdb disc stock consolegames"
# SQLite: AutoBleem's copy, sqlite3ab.c and .h of autobleem-core/lib_ableem/third_party/sqlite, wanted in src/sqlite
Q="-w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_DEPRECATED -DSQLITE_TEMP_STORE=3 -D_FILE_OFFSET_BITS=64"
# where, the C compiler, the C++ one, their flags, SQLite's own flags: the files at the same time
compile() {
	local T=$1 cc=$2 cxx=$3 flags=$4 qflags=$5 f jobs=()
	mkdir -p $T
	[ $T/sqlite.o -nt sqlite/sqlite3ab.c ] || { $cc $qflags $Q -c sqlite/sqlite3ab.c -o $T/sqlite.o & jobs+=($!); }
	for f in $CS; do fresh $T/$f || { $cc $flags $C -MMD -c $f.c -o $T/$f.o & jobs+=($!); }; done
	for f in $CPPS; do fresh $T/$f || { $cxx $flags $C -std=c++14 -MMD -c $f.cpp -o $T/$f.o & jobs+=($!); }; done
	for f in "${jobs[@]}"; do wait $f || return 1; done
}
# is the object newer than all it is made of?
fresh() {
	local d
	[ -s $1.o ] && [ -s $1.d ] || return 1
	for d in $(sed 's/^[^:]*://; s/\\$//' $1.d) build.sh; do [ $1.o -nt $d ] || return 1; done
}
psc() {
	local A="--sysroot=/opt/psc/sysroot -march=armv7-a -mfpu=neon -mfloat-abi=hard" T=$OBJ/obj-psc
	compile $T $P-gcc $P-g++ "$A -Os -I/opt/psc/sdl2/include/SDL2 -D_REENTRANT" "$A -Os"
	$P-g++ $A -static-libstdc++ -static-libgcc $T/*.o -o /work/out/gdrive -L/opt/psc/sdl2/lib -lSDL2_image -lSDL2 -lm
	$P-strip /work/out/gdrive
	file /work/out/gdrive
	$P-readelf -d /work/out/gdrive | grep -E "NEEDED|RPATH|RUNPATH" || true
	echo "GLIBC needed: $($P-readelf -V /work/out/gdrive | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
}
host() {
	local T=$OBJ/obj-host S="-fsanitize=address,undefined -g -O0"
	compile $T gcc g++ "$S -w $(sdl2-config --cflags)" "-O1"
	g++ $S $T/*.o -o /work/out/gdrive-host -lSDL2_image $(sdl2-config --libs) -lm
	echo "host build ok"
}
RC=0
rm -f /tmp/psc.log /tmp/host.log
for b in ${@:-psc host}; do ( $b ) > /tmp/$b.log 2>&1 & done
for j in $(jobs -p); do wait $j || RC=1; done
cat /tmp/psc.log /tmp/host.log 2>/dev/null || true
exit $RC

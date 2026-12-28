#!/bin/bash
# Builds the extension "Console covers" with the headers of AutoBleem's SDK (autobleem-core), in the image AutoBleem is built in:
#   docker run --rm -v "<mods/g-drive-downloader>:/work" -v "<repos/autobleem-core>:/core:ro" \
#     ghcr.io/autobleem2/autobleem-build:latest bash /work/src/extension/build.sh
# AutoBleem loads it only when both were built for the same AB_SDK_ABI (gui/extension.h): after an update of AutoBleem that
# changes it, build it again. Without it the covers come back when the App is started.
set -euo pipefail
cd /work/src/extension
F="-std=c++14 -Os -Wall -fPIC -shared -fvisibility=hidden -fvisibility-inlines-hidden -DPLOG_DEFAULT_INSTANCE_ID=1 -I/core/src/code -I/core/lib_ableem/include -I/core/lib_ableem/third_party/plog"
OUT=/work/app/g-drive-downloader/extension/bin/psc/console-covers.so; mkdir -p "${OUT%/*}" /work/out
/opt/psc/bin/armv8-sony-linux-gnueabihf-g++ --sysroot=/opt/psc/sysroot -march=armv7-a -mfpu=neon -mfloat-abi=hard -DAB_PLATFORM_PSC $F console-covers.cpp -s -o $OUT &
g++ $F console-covers.cpp -o /work/out/console-covers-host.so &
wait %1; wait %2
R=/opt/psc/bin/armv8-sony-linux-gnueabihf-readelf
$R -d $OUT | grep NEEDED; $R -V $OUT | grep -oE 'GLIBC(XX)?_[0-9.]*' | sort -uV | tr '\n' ' '; echo; strings $OUT | grep '^sdk='; ls -l $OUT

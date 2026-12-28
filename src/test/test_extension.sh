#!/bin/bash
# The extension that covers the console's own games at AutoBleem's start: this machine's and the console's, on a pretended stick
#   docker run --rm --cap-add SYS_ADMIN -v "<mods/g-drive-downloader>:/work" -v "<repos/autobleem-core>:/core:ro" \
#     ghcr.io/autobleem2/autobleem-build:latest bash /work/src/test/test_extension.sh
A=/work/app/g-drive-downloader; T=/tmp/ext; L=/opt/psc/sysroot; bad=0; mkdir -p $T; cd $T
F="-std=c++14 -w -DPLOG_DEFAULT_INSTANCE_ID=1 -I/core/src/code -I/core/lib_ableem/include -I/core/lib_ableem/third_party/plog /work/src/test/test_extension.cpp"
g++ $F -o ext-host -ldl & /opt/psc/bin/armv8-sony-linux-gnueabihf-g++ --sysroot=$L -march=armv7-a -mfpu=neon -mfloat-abi=hard -DAB_PLATFORM_PSC $F -o ext-psc -ldl & wait
check() { "$@" && echo "  ok $W: $N" || { echo "  FAILED $W: $N"; bad=1; }; }
for W in host psc; do
	U=$T/$W; export AB_GAADATA=$U/gaadata AB_COVERS_RAM=$U/laid; mkdir -p $U/gaadata/4 $U/gaadata/9 $U/stick/Extensions $U/stick/Apps/g-drive-downloader
	cp -r $A/console-covers.sh $A/extension $U/stick/Apps/g-drive-downloader/; C=$U/stick/Apps/g-drive-downloader/console-covers; E=$U/stick/Extensions/console-covers
	echo own4 > $U/gaadata/4/SCUS-94163.png; echo own9 > $U/gaadata/9/SLUS-01111.png
	if [ $W = host ]; then SO=/work/out/console-covers-host.so; start() { ./ext-host $SO $E; }
	else SO=$A/extension/bin/psc/console-covers.so; start() { $L/lib/ld-linux-armhf.so.3 --library-path $L/lib/arm-linux-gnueabihf:$L/usr/arm-linux-gnueabihf/lib:$L/usr/lib/arm-linux-gnueabihf ./ext-psc $SO $E; }; fi
	N="nothing chosen"; check start; check grep -q own4 $U/gaadata/4/SCUS-94163.png; mkdir $C; echo mine4 > $C/SCUS-94163.png
	N="put into Extensions by the script"; check sh $U/stick/Apps/g-drive-downloader/console-covers.sh; check diff -r $A/extension $E
	umount $U/gaadata/4/SCUS-94163.png; rm -r $U/laid; N="the console's own after it was off"; check grep -q own4 $U/gaadata/4/SCUS-94163.png
	N="covered at the start"; check start; check grep -q mine4 $U/gaadata/4/SCUS-94163.png; check grep -q own9 $U/gaadata/9/SLUS-01111.png
	N="started again: laid once"; check start; check [ $(grep -c "$U/gaadata" /proc/mounts) = 1 ]
	N="another picture"; echo other4 > $C/SCUS-94163.png; check start; check grep -q other4 $U/gaadata/4/SCUS-94163.png
	N="its copy in RAM lost"; rm -r $U/laid; check start; check grep -q other4 $U/gaadata/4/SCUS-94163.png
	N="given up"; rm $C/*; check start; check grep -q own4 $U/gaadata/4/SCUS-94163.png; check [ $(grep -c "$U/gaadata" /proc/mounts) = 0 ]
	N="a cover for a game that is not there"; echo x > $C/XXXX-00000.png; echo mine9 > $C/SLUS-01111.png; check start; check grep -q mine9 $U/gaadata/9/SLUS-01111.png; umount $U/gaadata/9/SLUS-01111.png
	N="the App removed"; rm -r $U/stick/Apps/g-drive-downloader; check start
done
exit $bad

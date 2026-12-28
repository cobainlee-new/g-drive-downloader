#!/bin/sh
# Shows the covers chosen for the console's own 20 games: each PNG of the folder console-covers, named as the picture it
# stands for (SCUS-94163.png), is copied to RAM and laid over the console's own picture in /gaadata (a bind mount). Nothing
# is written to the console. When it is switched off its own covers are back, so this runs at each start of AutoBleem (the
# extension in extension/, put into Extensions/ with the first cover), at each start of the App and after each change.
# Exit 0: all is as chosen. (C) Cobain Lee.
APP=$(cd "$(dirname "$0")" && pwd) || exit 1
CHOSEN=$APP/console-covers
EXTENSIONS=$APP/../../Extensions
GAADATA=${AB_GAADATA:-/gaadata}
RAM=${AB_COVERS_RAM:-/tmp/console-covers}
rc=0

laid() { grep -qsF " $1 " /proc/mounts; }

# given up since, or its copy in RAM is gone: the console's own again
for own in $(grep -o " $GAADATA/[0-9]*/[^ ]*\.png " /proc/mounts); do
	name=${own##*/}
	[ -f "$CHOSEN/$name" ] && [ -f "$RAM/$name" ] && continue
	umount "$own" && rm -f "$RAM/$name" || rc=1
done

some=
for cover in "$CHOSEN"/*.png; do
	[ -f "$cover" ] || continue
	some=1
	name=${cover##*/}
	for own in "$GAADATA"/*/"$name"; do
		if [ ! -f "$own" ]; then
			echo "console covers: this console has no $name"
			rc=1
			continue
		fi
		mkdir -p "$RAM"
		# written into the copy there is: that is the file laid over the console's
		if ! cmp -s "$cover" "$RAM/$name" && ! cat "$cover" > "$RAM/$name"; then
			echo "console covers: $name could not be copied to RAM"
			laid "$own" && umount "$own"
			rm -f "$RAM/$name"
			rc=1
			continue
		fi
		laid "$own" || mount -o bind "$RAM/$name" "$own" || rc=1
	done
done

# the extension that does this at each start of AutoBleem, and a newer one after an update of the App. A file is never
# written into: AutoBleem may be running the old one
if [ -n "$some" ] && [ -d "$EXTENSIONS" ]; then
	for file in icon.png bin/psc/console-covers.so extension.ini; do
		from=$APP/extension/$file to=$EXTENSIONS/console-covers/$file
		[ -f "$from" ] && ! cmp -s "$from" "$to" || continue
		mkdir -p "${to%/*}" && cp "$from" "$to.new" && mv -f "$to.new" "$to" || rc=1
	done
fi
exit $rc

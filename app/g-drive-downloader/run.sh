#!/bin/sh
# G-Drive Downloader - an AutoBleem 2 App for the PlayStation Classic. (C) Cobain Lee.
#
# Brings games, memory cards, covers and overlays from one Google Drive folder shared with "Anyone with the link" to the
# USB stick. AutoBleem's program is not changed: its downloader (abfetch) is only run, its cover databases are only read.
# Rename writes the title of a game where AutoBleem's own does: in Game.ini and in its list of games. The covers of the
# console's own games are laid over theirs in RAM by console-covers.sh, at AutoBleem's start by extension/.

. "$(dirname "$0")/../../Autobleem/rc/app_env.sh"
cd "$AB_APP_DIR" || exit 1

LOG="$AB_APP_DIR/last-run.txt"	# on the stick, so it can be read on a PC
# the runs before go to logs/000001.txt, logs/000002.txt... Every one is kept, none is ever deleted or written over
mkdir -p "$AB_APP_DIR/logs"
keep_log() {
	[ -f "$1" ] || return 0
	n=$(ls "$AB_APP_DIR/logs" | grep '^[0-9][0-9][0-9][0-9][0-9][0-9]\.txt$' | tail -n 1)
	n=${n%.txt}
	n=$((1${n:-000000} + 1))
	while [ -e "$AB_APP_DIR/logs/${n#1}.txt" ]; do n=$((n + 1)); done
	mv "$1" "$AB_APP_DIR/logs/${n#1}.txt"
}
keep_log "$AB_APP_DIR/last-run.prev.txt"	# of an older copy of this App
keep_log "$LOG"
exec >"$LOG" 2>&1
echo "G-Drive Downloader 1.1 - $(date)"

# the covers of the console's own games: AutoBleem's start has seen to them, unless it could not load the extension
[ -d "$AB_APP_DIR/console-covers" ] && sh "$AB_APP_DIR/console-covers.sh"

# the launcher's own SDL2 and libraries, unpacked in RAM at boot
[ -d /tmp/lib ] && export LD_LIBRARY_PATH="/tmp/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
"$AB_APP_DIR/bin/gdrive" "$AB_APP_DIR/font.ttf"
echo "gdrive: exit $?"
exit 0

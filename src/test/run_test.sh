#!/bin/bash
# Tries gdrive-host with scripted buttons, a pretended Drive and screenshots; the scenarios at the same time, 10 at once.
# AutoBleem's own card code (/ab2 = repos/autobleem-core/lib_ableem, /ab2res = repos/autobleem/src/resources, only read) is the judge
# of the memory cards. (setarch: the memory checker fails at random with this kernel's address layout)
# --tmpfs /tmp: in RAM, else the App's sync() waits for a slow disk and scenarios run out of time.
#   docker run --rm --tmpfs /tmp:exec --cap-add SYS_ADMIN --security-opt seccomp=unconfined -v "<mods/g-drive-downloader>:/work" -v ...:/ab2:ro -v ...:/ab2res:ro \
#     ghcr.io/autobleem2/autobleem-build:latest bash -c "bash /work/src/build.sh host && bash /work/src/test/run_test.sh [scenarios]"
export SDL_VIDEODRIVER=dummy AB_DRIVE_TEST=1 ASAN_OPTIONS=detect_leaks=0
SRC=/work/src/test; A=/work/app/g-drive-downloader; OUT=/work/out/test; P=/tmp/pics; K=/tmp/cards
D=https://drive.google.com/drive/folders; MAIN=$D/main-folder-0001
fail() { echo "  FAILED $S: $1" >> $T/result; }
have() { [ -e "$1" ] || fail "no $1"; }
hasnt() { [ ! -e "$1" ] || fail "there is $1"; }
same() { cmp -s "$1" "$2" || fail "$1 is not $2"; }
said() { grep -q -- "$1" $T/log.txt || fail "not said: $1"; }
unsaid() { grep -q -- "$1" $T/log.txt && fail "said: $1"; }
# the App run with these steps (ui.c); "shot=x" is a picture of the screen
run() {
	cp $T/log.txt $T/log.all 2>/dev/null; rm -f $T/log.txt; local steps=$(echo "$1" | sed "s#shot=\([a-z0-9]*\)#shot=$T/\1.bmp#g")
	AB_STEPS="$steps" AB_QUIT_MS=${2:-50000} AB_ROOT=$T/usb AB_APP_DIR=$APP AB_DRIVE_TEMP=$T/ram AB_GAADATA=$T/gaadata AB_COVERS_RAM=$T/laid AB_DRIVE_FETCH=/tmp/fetch FAKE_STATE=$T timeout 55 setarch -R /tmp/gdrive $A/font.ttf 2>> $T/log.txt
	local rc=$?; [ $rc = 0 ] || fail "exit $rc"; hasnt $T/ram
	grep '^\[[^]]*\] at \(menu\|list\|popup\|warning\|keyboard\|Settings\|editor\|old and\|downloading\)' $T/log.txt | sed 's/^\[[^]]*\] at //' | uniq | awk '/^keyboard/ { k = $0; next } { if (k) print k; k = ""; print } END { if (k) print k }' > $T/way;	# of the typing only the end
	 cat $T/log.txt >> $T/log.all; echo "== $1" >> $T/ways; cat $T/way >> $T/ways; }
# the last screens the App went through were these, in this order, one a line (the beginning of each is enough)
way() { local n=$(echo "$1" | wc -l); tail -$n $T/way > $T/tail; local i=0 want is ok=1
	while IFS= read -r want && IFS= read -r is <&3; do [ "${is#"$want"}" != "$is" ] || ok=0; done < <(echo "$1") 3< $T/tail
	[ $(wc -l < $T/tail) = $n ] && [ $ok = 1 ] || { fail "the way was:"; sed 's/^/      /' $T/tail >> $T/result; }; }
game() { # folder, title, disc, serial, card
	mkdir -p "$G/$1" "$G/!SaveStates/${1##*/}/memcards"; printf '[Game]\nAutomation=0\nDiscs=%s\nMemcard=%s\nSerial=%s\nTitle=%s\n' "$3" "$5" "$4" "$2" > "$G/$1/Game.ini"; }
own() { cp $K/$2 "$G/!SaveStates/$1/memcards/card1.mcd"; }
usb() { T=/tmp/t-$S; bare; rm -rf $T; APP=$T/usb/Apps/g-drive-downloader; G=$T/usb/Games; mkdir -p $APP $G $T/usb/System/Processors/unzip $T/usb/System/Databases $T/usb/Autobleem/bin
	cp -r $A/images $A/no-cover.png $A/console-covers.sh $A/extension $APP/; mkdir $T/usb/Extensions; printf '\xef\xbb\xbf%s\r\n' "$MAIN?usp=sharing" > $APP/folder.txt; choices game-folder-0001; }
choices() { printf 'link=%s\nmain=My PSC\ngames=%s\tGames\ncards=%s\tMemory Cards\ncovers=%s\tCovers\noverlays=%s\tOverlays\n' $MAIN $D/$1 $D/card-folder-0001 $D/pics-folder-0001 $D/over-folder-0001 > $APP/settings.txt; }
# the console switched off and on: nothing is laid over its pictures
bare() { local m; for m in $(grep -o " $T/gaadata/[^ ]*" /proc/mounts); do umount $m; done; rm -rf $T/laid; }
# FULL=1: the console's 20 games; else one of them, Mr. Driller
games() { mkdir -p "$G/!MemCards/Shared" "$G/!MemCards/Old" "$G/!SaveStates/9/memcards"; cp -r /tmp/bases $T/usb/Autobleem/bin/db
	# Covers: Crash Bandicoot, Final Fantasy VII, Odd, Rayman, Tekken 3, Zero Divide | Mr. Driller (the console's)
	# Memory Cards: Old, Shared | Crash Bandicoot, Final Fantasy VII, Odd, Rayman, Tekken 3, Zero Divide | Mr. Driller
	cp /tmp/internal$FULL.db $T/usb/System/Databases/internal.db; gaadata; cp $K/shared.mcd "$G/!MemCards/Shared/card1.mcd"; cp $K/empty.mcd "$G/!MemCards/Shared/card2.mcd"; cp $K/full.mcd "$G/!MemCards/Old/card1.mcd"; own 9 empty.mcd
	game Crash "Crash Bandicoot" "Crash Bandicoot (USA)" SCUS-94900 SONY; own Crash mine-crash.mcd; cp $P/old.jpg "$G/Crash/Crash Bandicoot (USA).jpg"; cp $P/old.jpg "$G/Crash/back.jpg"; echo x > "$G/Crash/Crash Bandicoot (USA).bin"
	game RPG/FF7 "Final Fantasy VII" "FF7|@ Disc 1.chd,FF7 Disc 2.chd" SCUS-94163 ""; own FF7 empty.mcd
	game Rayman Rayman Rayman SLUS-00005 Shared; own Rayman empty.mcd; cp $P/red.png $G/Rayman/Rayman.png
	game Tekken "Tekken 3" Tekken SLUS-00402 Shared; own Tekken empty.mcd; game Odd Odd Odd "" SONY; own Odd text.mcd
	game Zero "Zero Divide" Zero SLUS-00594 Gone; echo "Cached_cover_path=$T/thumb.png" >> $G/Zero/Game.ini; cp $P/blue.png $T/thumb.png; mkdir -p "$G/New game"; sums > $T/before; }
gaadata() { local n s; while IFS='|' read n s; do mkdir -p $T/gaadata/$n; cp $P/blue.png $T/gaadata/$n/$s.png; done < /tmp/internal$FULL.txt; chmod a-w $T/gaadata/*/*; (cd $T/gaadata; md5sum */*) > $T/own; }
# a band of two pictures of the screen, from y to y: is it the "same" or "other"; with a sixth, only so far from the left (832: without
# the panel beside a list, whose cover comes when it comes)
band() { local r=$(python3 -c '
import sys
a, b = (open(f"{sys.argv[1]}/{x}.bmp", "rb").read() for x in sys.argv[2:4]); y0, y1, w, x = int(sys.argv[4]), int(sys.argv[5]), 1280 * 4, int(sys.argv[6]) * 4; n = len(a) - 720 * w
cut = lambda p: [p[n + y * w:n + y * w + x] for y in range(720 - y1, 720 - y0)]
print("same" if cut(a) == cut(b) else "other")' $T $1 $2 $3 $4 ${6:-1280}); [ "$r" = $5 ] || fail "$1 and $2, $3-$4: $r"; }
begin() { S=$1; usb; }
stick() { S=$1; usb; games; }
sums() { (cd $G; find . -type f ! -name pcsx.overlay.cfg -exec md5sum {} + | sort -k2); }
changed() { sums > $T/after; diff $T/before $T/after | grep '^[<>]' | cut -c1,2,37- | sort | tr '\n' '|'; }
expect() { local c="$(changed)"; [ "$c" = "$1" ] || fail "changed: $c"; }
only() { expect "< ./$1|> ./$1|"; }
saves() { setarch -R /tmp/ab2 list "$1"; }
sameSaves() { [ "$(saves "$1")" = "$(saves "$2")" ] || fail "$1 has not the saves of $2"; }
finish() { mkdir -p $OUT/$S; python3 /tmp/png.py $T; cp $T/*.png $T/log.all $T/ways $T/calls.txt $OUT/$S/ 2>/dev/null; rm -f $T/*.bmp; grep -q "ERROR: Addr\|runtime error\|no such step" $T/log.all && fail "sanitizer or step"; [ -e $T/result ] && cat $T/result || echo "  ok $S"; }
in_games() { [ "$(cd $G; find . -type f | sort | tr '\n' '|')" = "$1" ] || { fail "files"; (cd $G; find . -type f) >> $T/result; }; }

# ---------------------------------------------------------------- Settings and the menu
t_menu() { begin menu; run "shot=games,right,shot=cards,right,shot=covers,right,shot=overlays,right,shot=settings,right,left,left,back"; way $'menu | Games\nmenu | Memory Cards\nmenu | Covers\nmenu | Overlays\nmenu | Settings\nmenu | Games\nmenu | Settings\nmenu | Overlays'; said "exit"; finish; }
t_first() { begin first; rm $APP/folder.txt $APP/settings.txt	# no link: Games shows the way to Settings; nothing typed but the start of the address, then a folder
	run "ok,shot=ask,ok,shot=empty,down,ok,shot=linkfirst,down,ok,ok,ok,shot=keyboard,start,shot=wrong,ok,ok*12,start,shot=found,back,shot=games,back"	# once it is there, Back goes on to the games
	way $'menu | Games\npopup: Games: there is no\nSettings | link\nSettings | Games\npopup: The Google Drive link comes first | Type\npopup: The Google Drive link comes first | Back\nSettings | Games\npopup: The Google Drive link comes first | Type\nkeyboard\npopup: That is not\nkeyboard\nSettings | Games\nlist: More games  -  2 games\nmenu | Games'
	[ "$(cat $APP/settings.txt)" = "$(printf 'link=%s\nmain=Typed\ngames=%s\tGAME\ncards=%s\tmemory-cards\ncovers=%s\t02 - covers' $D/qqqqqqqqqqqq $D/more-folder-0001 $D/card-folder-0001 $D/pics-folder-0001)" ] || { fail settings; cat $APP/settings.txt >> $T/result; }
	[ "$(cat $APP/folder.txt)" = "$(printf '%s\r\n' $D/qqqqqqqqqqqq)" ] || fail folder.txt; finish; }
t_padback() { begin padback; local I=$T/sys/class/input w; [ -n "$ARM" ] && w="7fdb0000 0 0 0 0 0 0 0 0 0" || w="7fdb000000000000 0 0 0 0"	# a pad that connects while the App runs is announced afterwards (padback.h)
	mkdir -p $I; : > $T/told; input() { mkdir -p $T/new$1/event$2 $T/new$1/capabilities; echo "$3" > $T/new$1/capabilities/key; mkfifo $T/new$1/event$2/uevent; mv $T/new$1 $I/input$1; ( while [ -d $I ]; do echo "event$2 $(cat $I/input$1/event$2/uevent)" >> $T/told; done ) 2>/dev/null & }
	input 7 3 "$w"; export AB_SYS=$T AB_PADS_BACK_MS=500; ( until grep -qs "at menu" $T/log.txt; do sleep 0.1; done; input 8 4 0; input 9 5 "$w" ) & run "right*20,left*20,right*20,back"; [ -s $T/told ] && fail "told too early"
	sleep 2.5; [ "$(tr '\n' '|' < $T/told)" = "event5 remove|event5 add|" ] || fail "told: $(tr '\n' '|' < $T/told)"; said "event5) connected while the App ran: AutoBleem was told again"; rm -rf $T/sys; finish; }
t_keys() { begin keys; run "left,ok,ok,shot=small,l1,shot=capital,r1,shot=symbols,r1,shot=accents,l1,shot=accents2,r1,shot=more,l1,shot=more2,back,back,back"; finish; }	# to be looked at; u_keys checks them all
t_pasted() { begin pasted; rm $APP/settings.txt; printf '\xef\xbb\xbfMy notes\r\n%s\r\n%s' "$MAIN?usp=sharing" $D/more-folder-0001 > $APP/folder.txt; cp $APP/folder.txt $T/was	# from the PC: the names do; then another folder for the games
	run "ok,shot=games,back,left,ok,shot=settings,down,ok,shot=choose,down*2,ok,shot=chosen,back,right,ok,shot=other,back"
	way $'menu | Games\nlist: Games  -  14 games\nmenu | Games\nmenu | Settings\nSettings | link\nSettings | Games\nlist: Games folder  -  choose one | Games\nlist: Games folder  -  choose one | Memory Cards\nlist: Games folder  -  choose one | More games\nSettings | Games\nmenu | Settings\nmenu | Games\nlist: More games  -  2 games\nmenu | Games'
	said "the App takes one link; 1 after"; same $APP/folder.txt $T/was; grep -q "games=$D/more-folder-0001	More games" $APP/settings.txt || fail settings; finish; }
t_changed() { begin changed; sed -i 's/main-folder-0001/other-folder-01/' $APP/settings.txt; touch $APP/list-games.txt $APP/list-covers.txt $APP/list-cards.txt	# another link than before
	run "left,ok,shot=settings,back"; said "another link than before"; hasnt $APP/list-games.txt; hasnt $APP/list-cards.txt; grep -q "link=$MAIN" $APP/settings.txt && grep -q "cards=.*Memory Cards" $APP/settings.txt || fail settings; finish; }
t_notshared() { begin notshared; export FAKE_GONE=qqqqqqqqqqqq; cp $APP/settings.txt $T/was	# the link typed is not shared: the keyboard again; then left as it was
	run "left,ok,ok,triangle*16,ok*12,start,shot=told,ok,back,back"; way $'keyboard: The link of your main Google Drive folder | https://drive.google.com/drive/folders/qqqqqqqqqqqq\npopup: Google Drive does not show\nkeyboard: The link of your main Google Drive folder | https://drive.google.com/drive/folders/qqqqqqqqqqqq\nSettings | link\nmenu | Settings'
	same $APP/settings.txt $T/was; grep -q main-folder-0001 $APP/folder.txt || fail folder.txt; finish; }
t_nonet() { begin nonet; export FAKE_MODE=offline; echo notes >> $APP/folder.txt	# no network: the new link is kept, the folders are chosen later
	run "left,ok,ok,triangle*16,ok*12,start,shot=told,ok,shot=kept,down,ok,ok,back"; way $'Settings | link\nSettings | Games\npopup: No connection\nSettings | Games\nmenu | Settings'
	[ "$(cat $APP/settings.txt)" = "$(printf 'link=%s\nmain=' $D/qqqqqqqqqqqq)" ] || fail settings; [ "$(tr -d '\r' < $APP/folder.txt)" = "$(printf '%s\nnotes' $D/qqqqqqqqqqqq)" ] || { fail folder.txt; cat $APP/folder.txt >> $T/result; }
	export FAKE_MODE=; run "ok,back"; way $'menu | Games\nlist: More games  -  2 games\nmenu | Games'; finish; }
t_samelink() { begin samelink; choices more-folder-0001; run "left,ok,ok,start,shot=same,back,right,ok,back"; way $'list: More games  -  2 games\nmenu | Games'; grep -q more-folder $APP/settings.txt || fail settings; finish; }
t_nosub() { begin nosub; echo $D/none-folder-0001 > $APP/folder.txt; run "ok,shot=ask,back,left,ok,down*2,ok,shot=told,ok,back"; way $'menu | Games\npopup: The Games folder is not chosen yet\nmenu | Games\nmenu | Settings\nSettings | link\nSettings | Games\nSettings | Memory Cards\npopup: There are no folders in "Lonely"\nSettings | Memory Cards\nmenu | Settings'; finish; }
t_gone() { begin gone; choices gone-folder-0001; run "ok,shot=told,back,ok,ok,shot=settings,back,ok,ok,up,start,shot=again,back,shot=goeson,back"	# not put right: the menu; put right: on to the games
	way $'menu | Games\npopup: The folder "Games" is gone or not shared | Open Settings\nmenu | Games\npopup: The folder "Games" is gone or not shared | Open Settings\nSettings | Games\nmenu | Games\npopup: The folder "Games" is gone or not shared | Open Settings\nSettings | Games\nSettings | link\nlist: Games  -  14 games\nmenu | Games'; finish; }
t_stopread() { begin stopread; export FAKE_DELAY=4	# the reading stopped, wherever it is: back to where it was asked for
	run "ok,500!shot=reading,300!back,left,ok,start,700!back,down,ok,700!back,back,left*3,ok,back"; way $'menu | Games\nmenu | Settings\nSettings | link\nSettings | Games\nmenu | Settings\nmenu | Overlays\nmenu | Covers\nmenu | Memory Cards\nlist: Your memory cards\nmenu | Memory Cards'; finish; }
t_bigmain() { begin bigmain; rm $APP/settings.txt; echo $D/own-folder-00001 > $APP/folder.txt; run "left,ok,down,ok,r1*2,shot=list,back,back"; way $'list: Games folder  -  choose one\nlist: Games folder  -  choose one\nSettings | Games\nmenu | Settings'; finish; }

# ---------------------------------------------------------------- Games
t_several() { begin several	# two games marked (up = from the end: Tomb Raider zip, Tekken bin), downloaded
	run "ok,shot=list,up,square,up,square,shot=marked,ok,shot=told,ok,shot=after,back,back"; way $'list: Games  -  2 marked | Tekken 3\npopup: 2 games downloaded\nlist: Games  -  14 games | Tekken 3\nmenu | Games'
	have "$G/Tekken 3 (USA)/Tekken 3 (USA).bin"; have "$G/Tekken 3 (USA)/Tekken 3 (USA).cue"; have "$G/Tomb Raider (Europe)/Tomb Raider (Europe).zip"; [ -z "$(ls -A $APP/downloads)" ] || fail "downloads not empty"; finish; }
t_marks() { begin marks; run "ok,square,down*2,square,select,down,square,shot=one,start,shot=again,down,back,ok,shot=back,back"; way $'list: Games  -  14 games | Homebrew 02\nlist: Games  -  1 marked | Homebrew 02\nlist: Games  -  14 games | Crash\nlist: Games  -  14 games | Final\nmenu | Games\nlist: Games  -  14 games | Final\nmenu | Games'; finish; }
t_stop() { begin stop	# Crash stopped and kept, the App left; started again it goes on and finishes
	run "ok,ok,1900!shot=downloading,400!back,shot=question,down,ok,shot=back,back,back"; way $'list: Games  -  14 games | Crash\ndownloading\npopup: Stop the download?\npopup: Stop the download? | Stop - continue\nlist: Games  -  14 games | Crash Bandicoot (USA) |  | Unfinished\nmenu | Games'
	have "$APP/downloads/slow-crash-0001/Crash Bandicoot (USA).chd.part"; hasnt "$G/Crash Bandicoot (USA)"
	grep -q "Crash Bandicoot (USA).chd: [0-9.]* MB in [0-9]* s, [0-9.]* [KM]B/s" $T/log.txt || fail "no speed, stopped"
	run "ok,ok,ok,back,back"; grep -q "Crash Bandicoot (USA).chd: [0-9.]* MB in [0-9]* s, [0-9.]* [KM]B/s" $T/log.txt || fail "no speed, finished"; [ "$(stat -c %s "$G/Crash Bandicoot (USA)/Crash Bandicoot (USA).chd" 2>/dev/null)" = 6291456 ] || fail "size"; [ "$(ls "$G/Crash Bandicoot (USA)" | wc -l)" = 1 ] || fail "extra files"; finish; }
t_speed() { begin speed; export FAKE_SLOW=0.8	# 25 s of a download: a line every 10 s, and all of it at the end
	run "ok,ok,wait=23000,back,down,ok,back"; [ $(grep -c "MB, now [0-9.]* [KM]B/s" $T/log.txt) = 2 ] || fail "$(grep -c "MB, now" $T/log.txt) lines of speed"
	grep -q "Crash Bandicoot (USA).chd: [0-9.]* MB in 2[0-9] s, [0-9.]* [KM]B/s" $T/log.txt || fail "no speed at the end"; finish; }
t_delgame() { begin delgame; run "ok,ok,1500!back,up,ok,shot=list,back"; way $'popup: Stop the download? | Stop and delete\nlist: Games  -  14 games | Crash Bandicoot (USA) |  | Not downloaded\nmenu | Games'; hasnt $APP/downloads/slow-crash-0001; hasnt "$G/Crash Bandicoot (USA)"; finish; }
whole() { [ "$(stat -c %s "$G/Crash Bandicoot (USA)/Crash Bandicoot (USA).chd" 2>/dev/null)" = 6291456 ] && [ "$(md5sum < "$G/Crash Bandicoot (USA)/Crash Bandicoot (USA).chd")" = "$(python3 -c 'import sys; sys.stdout.write(("MComprHDslow-crash-0001" * 786432)[:6291456])' | md5sum)" ] || fail "not the whole game"; hasnt $APP/downloads/slow-crash-0001; }
tries() { [ "$(tr '\n' ' ' < $T/tries)" = "$1" ] || fail "tries from: $(tr '\n' ' ' < $T/tries)"; }
t_cut() { begin cut; export FAKE_CUT=6,-3,-3	# the line drops at the half, then the secure connection is not made, twice: it goes on by itself, from the half
	run "ok,ok,shot=told,ok,back"; way $'popup: Downloaded\nlist: Games  -  14 games | Crash Bandicoot (USA) | USB | In Games\nmenu | Games'; tries "0 3145728 3145728 3145728 "; whole; finish; }
kept() { begin kept$1; export FAKE_CUT=6,-$1	# an error at the half: what arrived is kept, the list says so, and the next time it goes on from there
	run "ok,ok,shot=told,ok,shot=unfinished,square,shot=marked,square,back"; way "popup: $2"$'\nlist: Games  -  14 games | Crash Bandicoot (USA) |  | Unfinished\nlist: Games  -  1 marked | Crash Bandicoot (USA) |  | Marked\nlist: Games  -  14 games | Crash Bandicoot (USA) |  | Unfinished\nmenu | Games'
	[ "$(stat -c %s "$APP/downloads/slow-crash-0001/Crash Bandicoot (USA).chd.part")" = 3145728 ] || fail "not kept"; hasnt "$G/Crash Bandicoot (USA)"
	run "ok,ok,ok,back"; tries "0 3145728 3145728 "; whole; finish; }
t_kept4() { kept 4 "Google Drive does not give it"; }
t_kept5() { kept 5 "The USB stick is full"; }
t_kept126() { kept 126 "AutoBleem's downloader (abfetch) did not start"; }
t_nothing() { begin nothing; export FAKE_CUT=-4	# an error before a byte came: nothing is left behind
	run "ok,ok,shot=told,ok,back"; way $'popup: Google Drive does not give it\nlist: Games  -  14 games | Crash Bandicoot (USA) |  | Not downloaded\nmenu | Games'; hasnt $APP/downloads/slow-crash-0001; finish; }
t_secret() { begin secret; rm $APP/settings.txt; echo "$D/1ZyXwVuTsRqPoNmLkJiHgFeDcBa543210?usp=sharing" > $APP/folder.txt	# no link and no id in the log, not even in what abfetch says
	run "ok,ok,shot=told,ok,start,back"; grep -q "id=1MnBvCxZlKjHgFdSaPoIuYtReWq135790" $T/calls.txt && grep -q "folders/1ZyXwVuTsRqPoNmLkJiHgFeDcBa543210" $APP/settings.txt || fail "the ids are not used whole"
	said "Google Drive link: https://drive.google.com/drive/folders/1ZyX...;"; said "abfetch: the server answered 404 for .*id=1MnB..."; export FAKE_GONE=1QwErTyUiOpAsDfGhJkLzXcVbNm098765; run "ok,ok,back,back"; said "reading https://.*id=1QwE...: 4"
	grep -E "TsRqPo|OpAsDf|KjHgFd" $T/log.all && fail "an id in the log"; finish; }
t_quota() { begin quota; run "ok,down,ok,shot=refused,ok,back"; way $'popup: Google Drive refused it\nlist: Games  -  14 games | Final\nmenu | Games'; hasnt "$G/Final Fantasy VII (USA)"; finish; }
t_discs() { begin discs	# Resident Evil 2 - it is the last row then - and Spyro whose line drops once
	run "ok,up*4,ok,ok,up*3,ok,ok,back"; have "$G/Resident Evil 2 (USA)/disc1.chd"; have "$G/Resident Evil 2 (USA)/disc2.chd"; [ "$(stat -c %s "$G/Spyro the Dragon (USA)/Spyro the Dragon (USA).chd" 2>/dev/null)" = 300000 ] || fail "spyro"; finish; }
t_nozip() { begin nozip; rmdir $T/usb/System/Processors/unzip; run "ok,up,ok,shot=ask,ok,back"; way $'list: Games  -  14 games | Tomb\npopup: AutoBleem\'s unzip\nlist: Games  -  14 games | Tomb\nmenu | Games'; finish; }
t_rename() { begin rename; local g="$G/Crash Bandicoot (USA)" db=$T/usb/System/Databases/regional.db	# Triangle: only on a game AutoBleem has scanned; the others have no such button
	ini() { [ "$(cat "$g/Game.ini")" = "$(printf '[Game]\nAutomation=0\nDiscs=c.chd\nMemcard=SONY\nSerial=SCUS-94900\nTitle=%s' "$1")" ] || { fail "Game.ini, not $1"; cat "$g/Game.ini" >> $T/result; }; [ "$(ls -A "$g")" = Game.ini ] || fail "left in the game's folder"; }
	list() { local is=$(python3 -c 'import sqlite3, sys; print("|".join("%s,%s,%s" % r for r in sqlite3.connect(sys.argv[1]).execute("select GAME_TITLE_STRING, PUBLISHER_NAME, HISTORY from GAME order by GAME_ID")))' $db); [ "$is" = "$1,Sony,3|Crash Bandicoot,Other,4" ] || fail "AutoBleem's list: $is"; hasnt $db-journal; }
	game "Crash Bandicoot (USA)" "Crash Bandicoot" c.chd SCUS-94900 SONY; mkdir "$G/Tekken 3 (USA)"
	python3 -c 'import sqlite3, sys; d = sqlite3.connect(sys.argv[1]); d.execute("create table GAME (GAME_ID integer primary key, GAME_TITLE_STRING text, PUBLISHER_NAME text, PATH text null, HISTORY integer)"); d.executemany("insert into GAME values (?,?,?,?,?)", [(1, "Crash Bandicoot", "Sony", sys.argv[2] + "/", 3), (2, "Crash Bandicoot", "Other", sys.argv[2] + " 2/", 4)]); d.commit()' $db "$g"
	run "ok,up*2,shot=button,triangle,shot=keyboard,back,down,triangle,shot=unscanned,down,triangle,shot=nobutton,back"; ini "Crash Bandicoot"; list "Crash Bandicoot"
	way $'keyboard: New name for Crash Bandicoot | Crash Bandicoot (USA)\nlist: Games  -  14 games | Crash\nlist: Games  -  14 games | Tekken 3 (USA) | USB | In Games\nlist: Games  -  14 games | Final\nmenu | Games'
	run "ok,up*2,triangle,triangle*21,square,start,shot=noname,ok,shot=typeagain,back,back"; ini "Crash Bandicoot"; list "Crash Bandicoot"; way $'popup: A name needs\nkeyboard: New name for\nlist: Games\nmenu | Games'
	run "ok,up*2,triangle,start,shot=told,ok,down*2,square,up*2,shot=marked,back"; ini "Crash Bandicoot (USA)"; list "Crash Bandicoot (USA)"; way $'popup: Renamed - AutoBleem shows it\nlist: Games  -  14 games | Crash\nlist: Games  -  14 games | Tekken\nlist: Games  -  14 games | Final\nlist: Games  -  1 marked | Final\nlist: Games  -  1 marked | Tekken\nlist: Games  -  1 marked | Crash\nmenu | Games'
	run "ok,up*2,triangle,triangle*6,start,ok,triangle,triangle*6,start,shot=same,ok,back"; ini "Crash Bandicoot"; list "Crash Bandicoot"; way $'popup: It has that name already\nlist: Games\nmenu | Games'
	rm $db; run "ok,up*2,triangle,start,shot=nolist,ok,back"; ini "Crash Bandicoot (USA)"; hasnt $db; way $'popup: Renamed - now choose Re-scan games\nlist: Games\nmenu | Games'; finish; }	# without AutoBleem's list
t_offline() { begin offline; run "ok,back"; have $APP/list-games.txt; export FAKE_MODE=offline; run "ok,shot=told,ok,shot=cached,back,ok,start,ok,back"
	way $'menu | Games\npopup: No connection to Google Drive\nlist: Games  -  14 games\nmenu | Games\nlist: Games  -  14 games\npopup: No connection\nlist: Games  -  14 games\nmenu | Games'; finish; }
t_nolist() { begin nolist; export FAKE_MODE=offline; run "ok,shot=told,ok,right*2,ok,ok,ok,ok,back,back"; way $'menu | Games\npopup: No connection\nmenu | Games\nmenu | Memory Cards\nmenu | Covers\nlist: Your games  -  0\nmenu | Covers'; finish; }
t_own() { begin own; choices own-folder-00001	# a folder for each game: 60 of them; Homebrew Demo (.img), Rayman and Final Fantasy VII taken
	run "ok,shot=list,square,down,square,up*2,square,shot=marked,ok,shot=told,ok,back"; said "Games: 60 in 61 folders of \"PSC\""
	in_games "./Final Fantasy VII/FF7 (Disc 1).bin|./Final Fantasy VII/FF7 (Disc 1).cue|./Final Fantasy VII/FF7 (Disc 2).bin|./Final Fantasy VII/FF7 (Disc 2).cue|./Final Fantasy VII/FF7 (Disc 3).bin|./Final Fantasy VII/FF7 (Disc 3).cue|./Homebrew Demo/demo.cue|./Homebrew Demo/demo.img|./Rayman/game.bin|./Rayman/game.cue|"; finish; }
t_folders() { begin folders; choices disc-folder-0001	# "Game (Disc 1)" and "Game (Disc 2)" folders: bin + cue, img alone, the same names in both
	run "ok,shot=list,square,down,square,down,square,ok,shot=told,ok,shot=after,back"; said "Games: 3 in 7 folders"
	in_games "./Img Game/img1.cue|./Img Game/img1.img|./Img Game/img2.cue|./Img Game/img2.img|./Resident Evil 2 - Dual Shock Ver. (USA)/Resident Evil 2 - Dual Shock Ver. (USA) (Disc 1).bin|./Resident Evil 2 - Dual Shock Ver. (USA)/Resident Evil 2 - Dual Shock Ver. (USA) (Disc 1).cue|./Resident Evil 2 - Dual Shock Ver. (USA)/Resident Evil 2 - Dual Shock Ver. (USA) (Disc 2).bin|./Resident Evil 2 - Dual Shock Ver. (USA)/Resident Evil 2 - Dual Shock Ver. (USA) (Disc 2).cue|./Same/Disc 1 - Game.bin|./Same/Disc 1 - game.cue|./Same/Disc 2 - Game.bin|./Same/Disc 2 - game.cue|"
	grep -q 'FILE "Disc 2 - Game.bin" BINARY' "$G/Same/Disc 2 - game.cue" || fail "mended cue"; grep -q 'FILE "img2.img"' "$G/Img Game/img2.cue" || fail "img cue"; finish; }

# ---------------------------------------------------------------- the cover beside the games
# the last covers shown, one a line: "game: how: cover"
shown() { local n=$(echo "$1" | wc -l); [ "$(grep -E ': (S[CL][A-Z]{2}-[0-9]{5}|a disc without a number|by its name|no disc number): ' $T/log.txt | tail -$n | sed 's/^\[[^]]*\] //')" = "$1" ] || { fail "the covers were:"; grep -E ': (S[CL][A-Z]{2}-|a disc|by its|no disc)' $T/log.txt >> $T/result; }; }
begun() { [ "$(sort $T/begun.txt 2>/dev/null | tr '\n' ' ')" = "$1" ] || fail "begun: $(tr '\n' ' ' < $T/begun.txt)"; hasnt $T/whole.txt; }
numbers() { begin $1; choices numb-folder-0001; cp -r /tmp/bases $T/usb/Autobleem/bin/db; }
t_preview() { numbers preview	# by the name, if it is a cover's; else by the disc's number: only the beginning of the first track is fetched, and once
	N="wait=1500"; [ -z "$ARM" ] || N="wait=3500";	# (the console's program runs emulated)
	run "ok,$N,shot=crash,down,$N,shot=none,down,$N,shot=other,down,$N,shot=refused,down,$N,shot=suffixed,down,$N,shot=nameonly,down,$N,shot=euro,down,$N,shot=tekken,down,$N,shot=zero,back"
	shown $'Crash by number: SCUS-94900: Crash Bandicoot, USA\nDemo without a number: a disc without a number: no cover\nFinal Fantasy VII (USA): by its name: Final Fantasy VII, USA\nRefused: no disc number: Google Drive refused it - try again later\nSuffixed Mod: SLES-12345: Suffixed, Europe\nTekken 3: by its name: no cover\nTekken 3 (Europe): by its name: Tekken 3, Europe\nTekken 3 (USA): by its name: Tekken 3, USA\nZero Divide (Japan): by its name: Zero Divide, Japan'
	W="iso-SCUS94900-01 iso-SLES12345-41 iso-none-11 "; begun "$W"; [ "$(cut -f2 $APP/disc-numbers.txt | sort | tr '\n' ' ')" = " SCUS-94900 SLES-12345 " ] || fail disc-numbers.txt; grep -q "id=iso-SCES" $T/calls.txt && fail "Google was asked for a game with a cover's name"
	run "ok,$N,shot=again,down,$N,back"; shown $'Crash by number: SCUS-94900: Crash Bandicoot, USA\nDemo without a number: a disc without a number: no cover'; begun "$W"	# the App started again: known
	run "ok,start,$N,back"; begun "iso-SCUS94900-01 iso-SCUS94900-01 iso-SLES12345-41 iso-none-11 "; [ "$(wc -l < $APP/disc-numbers.txt)" = 1 ] || fail "not forgotten"; finish; }
t_prescroll() { numbers prescroll; run "ok,down*8,up*8,down*4,back"; [ -e $T/begun.txt ] && [ $(wc -l < $T/begun.txt) -gt 1 ] && fail "fetched while scrolling: $(cat $T/begun.txt)"; hasnt $T/whole.txt; finish; }
t_predown() { numbers predown; export FAKE_SLOW=0.05	# downloaded at once, before the cursor rested: the number comes with the game, no other fetch; then in Games, not scanned yet: still that cover
	run "ok,ok,400!shot=early,900!shot=downloading,wait=2500,ok,wait=600,shot=after,back"; shown "Crash by number: SCUS-94900: Crash Bandicoot, USA"; [ "$(grep -c '^iso-SCUS94900-01$' $T/begun.txt)" = 1 ] || fail "fetched twice"; have "$G/Crash by number/Crash by number (Track 1).bin"
	grep -q "SCUS-94900" $APP/disc-numbers.txt || fail "not kept"; rm $APP/disc-numbers.txt; run "ok,down*4,wait=900,shot=there,up*4,wait=900,back"; [ "$(grep -c '^iso-SCUS94900-01$' $T/begun.txt)" = 1 ] || fail "fetched, though it is on the stick"; finish; }
t_prequeue() { numbers prequeue; export FAKE_SLOW=0.05	# two marked: each has its own cover while it comes, by its number or its name; then the list again: by the number on the stick, as AutoBleem
	run "ok,down*4,wait=1500,square,down*3,square,ok,1200!shot=first,wait=4000,1200!shot=second,wait=4000,ok,wait=600,back"; shown $'Tekken 3 (USA): by its name: Tekken 3, USA\nTekken 3 (USA): SCES-01237: Tekken 3, Europe'; said "Suffixed Mod: SLES-12345: Suffixed, Europe"
	[ "$(grep -c "^iso-SCES01237-51$" $T/begun.txt)" = 1 ] || fail "fetched twice"; have "$G/Suffixed Mod/Suffixed Mod (Track 1).bin"; have "$G/Tekken 3 (USA)/Tekken 3 (USA) (Track 1).bin"; finish; }
t_prestick() { full prestick; choices numb-folder-0001; game "Crash by number" "My Crash" c.bin SCUS-94900 SONY; cp $P/red.png "$G/Crash by number/c.png"; game "Suffixed Mod" Suffixed s.bin SLES-12345 SONY	# in Games and scanned: the cover it has now, or none; the console's
	run "ok,up,wait=600,shot=lastconsole,up*19,wait=600,shot=console,up,wait=600,shot=none,up,wait=600,shot=own,back"; [ -e $T/begun.txt ] && fail "fetched: $(cat $T/begun.txt)"; expect "> ./Crash by number/Game.ini|> ./Crash by number/c.png|> ./Suffixed Mod/Game.ini|"; finish; }
t_preoff() { numbers preoff; run "ok,back"; export FAKE_MODE=offline; run "ok,ok,wait=1500,shot=told,down*6,wait=900,shot=name,back"; shown $'Crash by number: no disc number: No connection to Google Drive - is the Wi-Fi on?\nTekken 3 (Europe): by its name: Tekken 3, Europe'; hasnt $APP/disc-numbers.txt; finish; }
t_prerefused() { numbers prerefused; choices numb-folder-0002; local N="wait=1500"; [ -z "$ARM" ] || N="wait=3500"	# not asked for when the name tells the cover; else why not, and it is asked for once
	asked() { grep -c "id=iso-quota-7$1" $T/calls.txt; }
	run "ok,down,$N,shot=named,down,$N,shot=why,up,wait=500,down,$N,shot=again,back,ok,wait=500,back"; shown $'Final Fantasy VII (USA): by its name: Final Fantasy VII, USA\nMystery Mod: no disc number: Google Drive refused it - try again later\nMystery Mod: no disc number: Google Drive refused it - try again later'
	[ "$(asked 1) $(asked 2)" = "0 1" ] || fail "asked $(asked 1) and $(asked 2) times"; run "ok,start,down*2,$N,back"; [ "$(asked 1) $(asked 2)" = "0 2" ] || fail "not asked again after Read again"; finish; }
t_prenobase() { begin prenobase; choices numb-folder-0001; run "ok,wait=5000,shot=none,back"; shown "Crash by number: SCUS-94900: no cover"; finish; }

# ---------------------------------------------------------------- Covers
C="right*2,ok"; CRASH="Crash/Crash Bandicoot (USA)"
t_replace() { stick replace	# a .jpg cover replaced by a .png; the game's other files stay; done: the games again, without the steps in between
	run "$C,wait=600,shot=games,ok,shot=source,ok,wait=1200,shot=pictures,ok,shot=change,ok,shot=told,ok,wait=300,shot=after,back,shot=menu,back"
	way $'menu | Games\nmenu | Memory Cards\nmenu | Covers\nlist: Your games  -  7 | Crash\npopup: Crash Bandicoot | A picture\nlist: Cover for Crash Bandicoot | Crash Bandicoot (USA)\nold and new cover\npopup: Done\nlist: Your games  -  7 | Crash Bandicoot | USB | New cover\nmenu | Covers'
	same "$G/$CRASH.png" $P/red.png; expect "< ./$CRASH.jpg|> ./$CRASH.png|"; finish; }
t_add() { stick add; run "$C,down,ok,ok,ok,ok,ok"; same "$G/RPG/FF7/FF7, Disc 1.chd.jpg" $P/green.jpg; expect "> ./RPG/FF7/FF7, Disc 1.chd.jpg|"; finish; }
t_over() { stick over; run "$C,down*3,ok,ok,ok,ok,ok"; same $G/Rayman/Rayman.png $P/blue.png; expect "< ./Rayman/Rayman.png|> ./Rayman/Rayman.png|"; finish; }
t_serial() { stick serial; run "$C,up*2,ok,ok,ok,ok,ok"; same $G/Zero/Zero.jpg $P/green.jpg; expect "> ./Zero/Zero.jpg|"; finish; }
t_big() { stick big; run "$C,up*3,ok,ok,ok,ok,ok"; expect "> ./Tekken/Tekken.jpg|"; said "3000 x 2000 made 1024 x 682: ok"; finish; }
t_covback() { stick covback; run "$C,ok,ok,ok,back,back,back,back"; way $'list: Cover for\nold and new cover\nlist: Cover for\npopup: Crash Bandicoot | A picture\nlist: Your games\nmenu | Covers'; expect ""; finish; }
t_refused() { stick refused	# from Crash: a WebP called .png is 23 on, then the page of the daily limit
	run "$C,ok,ok,down*23,ok,shot=told,ok,down,ok,shot=quota,ok,back"; way $'list: Cover for Crash Bandicoot | Not a picture\npopup: It is not a PNG\nlist: Cover for Crash Bandicoot | Not a picture\nlist: Cover for Crash Bandicoot | Quota\npopup: Google Drive refused it\nlist: Cover for Crash Bandicoot | Quota\npopup: Crash Bandicoot | A picture'; expect ""; finish; }
t_covstop() { stick covstop; run "$C,ok,ok,up*2,shot=x,ok,900!shot=waiting,300!back,back,back,back,back" 40000; expect ""; way $'popup: Crash Bandicoot | A picture\nlist: Your games\nmenu | Covers'; finish; }
t_covfail() { stick covfail; mkdir "$G/$CRASH.png.new"; run "$C,ok,ok,ok,ok,shot=told,ok,back,back"; expect ""; way $'old and new cover\npopup: The cover could not be written\nold and new cover\nlist: Cover for\npopup: Crash Bandicoot | A picture'; finish; }
t_covoff() { stick covoff; export FAKE_MODE=offline; run "$C,ok,ok,shot=told,ok,down,ok,shot=base,back,back"; way $'popup: Crash Bandicoot | A picture\npopup: No connection\npopup: Crash Bandicoot | A picture\npopup: Crash Bandicoot | A cover from\nlist: Cover for\npopup: Crash Bandicoot | A cover from\nlist: Your games'; expect ""; finish; }
t_covnolink() { stick covnolink; rm $APP/folder.txt $APP/settings.txt; run "$C,ok,ok,shot=ask,ok,shot=settings,back,ok,back,back,back"	# from the popup to Settings and back to the popup
	way $'popup: Crash Bandicoot | A picture\npopup: Covers: there is no\nSettings | link\npopup: Crash Bandicoot | A picture\npopup: Covers: there is no\npopup: Crash Bandicoot | A picture\nlist: Your games\nmenu | Covers'
	run "$C,ok,ok,ok,ok,ok*12,start,shot=found,back,shot=goeson,back,back,back"	# the link typed there: on to the pictures
	way $'popup: Covers: there is no\nSettings | link\nkeyboard\nSettings | link\nlist: Cover for Crash Bandicoot\npopup: Crash Bandicoot | A picture\nlist: Your games\nmenu | Covers'; finish; }
t_readagain() { stick readagain	# Start reads the folder again in the other tabs too, Triangle does not
	run "right*3,ok,ok,triangle,shot=overlays,start,back,back"; [ $(grep -c "id=over-folder-0001" $T/calls.txt) = 2 ] || fail "overlays: read $(grep -c "id=over-folder-0001" $T/calls.txt) times"
	run "right,ok,down*2,ok,ok,triangle,shot=cards,start,back,back,back"; [ $(grep -c "id=card-folder-0001" $T/calls.txt) = 2 ] || fail "cards: read $(grep -c "id=card-folder-0001" $T/calls.txt) times"; expect ""; finish; }
t_covagain() { stick covagain; run "$C,ok,ok,down,start,shot=again,back,back"; way $'list: Cover for Crash Bandicoot | Crash\nlist: Cover for Crash Bandicoot | Final\nlist: Cover for Crash Bandicoot | Crash\npopup: Crash Bandicoot | A picture\nlist: Your games'; finish; }
t_nogames() { begin nogames; run "$C,shot=none,ok,down,back"; way $'menu | Covers\nlist: Your games  -  0\nmenu | Covers'; finish; }
t_base() { stick base; run "$C,ok,down,ok,wait=700,shot=pictures,ok,shot=change,ok,ok,ok"; same "$G/$CRASH.jpg" $P/green.jpg; expect "< ./$CRASH.jpg|> ./$CRASH.jpg|"; way $'old and new cover\npopup: Done\nlist: Your games  -  7 | Crash\npopup: Crash Bandicoot | A cover from'; finish; }
t_basename() { stick basename; run "$C,up*2,ok,down,ok,ok,ok,ok"; same $G/Zero/Zero.png $P/red.png; expect "> ./Zero/Zero.png|"; finish; }
t_basebad() { stick basebad; run "$C,down*3,ok,down,ok,ok,shot=told,ok"; expect ""; said "could not be read from AutoBleem\|cannot read this picture\|not a PNG"; finish; }
t_nobase() { stick nobase; rm -r $T/usb/Autobleem/bin/db; run "$C,ok,down,ok,shot=told,ok,back"; way $'popup: Crash Bandicoot | A cover from\npopup: AutoBleem\'s cover databases\npopup: Crash Bandicoot | A cover from\nlist: Your games'; expect ""; finish; }
NO="$C,ok,up*2,ok"
t_empty() { stick empty	# no cover wanted: No, then Yes; the next time it is known; then a cover again
	run "$NO,shot=sure,ok,shot=no,back"; way $'popup: Leave it without\npopup: Crash Bandicoot | No cover\nlist: Your games'; expect ""
	run "$NO,up,ok,shot=told,ok,shot=games"; way $'popup: Done\nlist: Your games  -  7 | Crash Bandicoot | USB | Blank cover'; expect "< ./$CRASH.jpg|> ./$CRASH.png|"; cmp -s "$G/$CRASH.png" $APP/no-cover.png && fail "no remark in it"
	run "$NO,shot=again,ok"; [ "$(changed)" = "< ./$CRASH.jpg|> ./$CRASH.png|" ] || fail "not written again"
	run "$C,ok,down,ok,ok,ok,ok"; expect "< ./$CRASH.jpg|> ./$CRASH.jpg|"; finish; }
t_delcover() { stick delcover; X="$C,ok,up,ok"; run "$X,shot=sure,ok"; expect ""; run "$X,up,ok,shot=told,ok,shot=games"; way $'popup: Deleted\nlist: Your games  -  7 | Crash Bandicoot | USB | No cover'; expect "< ./$CRASH.jpg|"
	run "$C,ok,up,shot=none,back"; way $'popup: Crash Bandicoot | A picture\npopup: Crash Bandicoot | No cover\nlist: Your games'; expect "< ./$CRASH.jpg|"; finish; }	# nothing to delete: not offered
t_covstates() { stick covstates; run "$C,shot=list,down,up*3,back"	# its own, none, the console's, a thumbnail of AutoBleem's
	way $'list: Your games  -  7 | Crash Bandicoot | USB | Cover\nlist: Your games  -  7 | Final Fantasy VII | USB | No cover\nlist: Your games  -  7 | Crash Bandicoot | USB | Cover\nlist: Your games  -  7 | Mr. Driller | Console | Cover\nlist: Your games  -  7 | Zero Divide | USB | Cover\nmenu | Covers'; expect ""; finish; }
t_nopicture() { stick nopicture; rm $APP/no-cover.png; run "$NO,up,ok,shot=told,ok"; expect ""; said "no-cover.png was not found"; finish; }

# ---------------------------------------------------------------- Overlays: the pictures by name are Bezel (folder Rayman), Crash, Final Fantasy VII (too large), Jpeg, Quota, Solid
O="right*3,ok"
overlays() { [ "$(cd $T/usb/Overlays 2>/dev/null && ls -A | sort | tr '\n' '|')" = "$1" ] || { fail "Overlays:"; ls -A $T/usb/Overlays >> $T/result; }; expect ""; }
# what the emulator is told of a game: its own file, line by line
ovcfg() { [ "$(cat "$G/!SaveStates/$1/pcsx.overlay.cfg" 2>/dev/null | tr '\n' '|')" = "$2" ] || fail "pcsx.overlay.cfg of $1"; }
t_ovnew() { stick ovnew	# the first one of all: the folder is made; the pictures open at once, and with an overlay there is a choice
	run "$O,wait=400,shot=games,ok,wait=1200,shot=pictures,ok,shot=change,ok,shot=told,ok,wait=300,shot=after,ok,shot=source,back,back,back"
	way $'menu | Games\nmenu | Memory Cards\nmenu | Covers\nmenu | Overlays\nlist: Your games  -  7 | Crash Bandicoot | USB | No overlay\nlist: Overlay for Crash Bandicoot | Crash Bandicoot (USA) overlay\nold and new overlay\npopup: Done\nlist: Your games  -  7 | Crash Bandicoot | USB | New overlay\npopup: Crash Bandicoot | A picture\nlist: Your games  -  7 | Crash\nmenu | Overlays'
	overlays "Crash.png|"; same $T/usb/Overlays/Crash.png $P/frame.png; ovcfg Crash "ab_ovl_on = 1|ab_overlay = Crash.png|"; finish; }
# the settings saved in the emulator are told too, and only the overlay in them; those from before there were overlays are left
t_ovcustom() { stick ovcustom; local c="$G/!SaveStates/Crash/pcsx.custom.cfg" z=$T/custom; printf 'scanlines = 1\nab_ovl_on = 0\nab_ovl_level = 0\nab_overlay = Dark frame.png\nbind a = 1\n' > "$c"
	run "$O,ok,ok,ok,ok"; ovcfg Crash "ab_ovl_on = 1|ab_overlay = Crash.png|"; printf 'scanlines = 1\nab_ovl_on = 1\nab_ovl_level = 0x64\nab_overlay = Crash.png\nbind a = 1\n' > $z; same "$c" $z
	run "$O,ok,down,ok,up,ok,ok"; hasnt "$G/!SaveStates/Crash/pcsx.overlay.cfg"; sed -i "s/ab_ovl_on = 1/ab_ovl_on = 0/" $z; same "$c" $z
	printf 'scanlines = 1\n' > "$c"; cp "$c" $z; run "$O,ok,ok,ok,ok"; same "$c" $z; ovcfg Crash "ab_ovl_on = 1|ab_overlay = Crash.png|"
	printf 'scanlines = 1\nab_ovl_on = 1\nab_ovl_level = 32\nab_overlay = Dark frame.png\n' > "$c"; cp "$c" $z; run "$O,ok,down,ok,up,ok,ok"; same "$c" $z; hasnt $T/usb/Overlays/Crash.png; finish; }
t_ovnocfg() { stick ovnocfg; rm -r "$G/!SaveStates/Crash"; echo x > "$G/!SaveStates/Crash"; sums > $T/before; run "$O,ok,ok,ok,shot=told,ok"; way $'popup: The overlay is saved, but not turned on\nlist: Your games'; overlays "Crash.png|"; finish; }
t_ovreplace() { stick ovreplace; mkdir $T/usb/Overlays; cp $P/solid.png $T/usb/Overlays/Crash.png; cp $P/solid.png "$T/usb/Overlays/Dark frame.png"
	run "$O,wait=400,shot=games,ok,ok,ok,shot=change,ok,ok"; overlays "Crash.png|Dark frame.png|"; same $T/usb/Overlays/Crash.png $P/frame.png; same "$T/usb/Overlays/Dark frame.png" $P/solid.png; finish; }
t_ovdelete() { stick ovdelete; X="$O,ok,down,ok"; run "$O,ok,back"; way $'list: Your games  -  7 | Crash\nlist: Overlay for Crash Bandicoot\nlist: Your games  -  7 | Crash'
	mkdir $T/usb/Overlays; cp $P/frame.png $T/usb/Overlays/Crash.png; cp $P/frame.png $T/usb/Overlays/Rayman.png; run "$X,shot=sure,ok"; overlays "Crash.png|Rayman.png|"
	run "$X,up,ok,shot=told,ok,shot=games"; overlays "Rayman.png|"; way $'popup: Deleted\nlist: Your games  -  7 | Crash Bandicoot | USB | No overlay'; finish; }
t_ovwide() { stick ovwide; run "$O,down,ok,ok,shot=change,ok,ok"; overlays "FF7.png|"; said "4000 x 2250 made 1920 x 1080: ok"; finish; }
t_ovdir() { stick ovdir; run "$O,down*3,ok,ok,ok,ok"; overlays "Rayman.png|"; same $T/usb/Overlays/Rayman.png $P/frame.png; finish; }	# Rayman/bezel.png
t_ovbad() { stick ovbad	# from Crash: 2 on a JPEG called .png, 1 more the page of the daily limit, 1 more one that is not transparent
	run "$O,ok,down*2,ok,shot=jpeg,ok,down,ok,shot=quota,ok,down,wait=1200,shot=solid,ok,shot=change,back,back"
	way $'list: Overlay for Crash Bandicoot | Jpeg\npopup: It is not a PNG\nlist: Overlay for Crash Bandicoot | Jpeg\nlist: Overlay for Crash Bandicoot | Quota\npopup: Google Drive refused it\nlist: Overlay for Crash Bandicoot | Quota\nlist: Overlay for Crash Bandicoot | Solid\nold and new overlay\nlist: Overlay for Crash Bandicoot | Solid\nlist: Your games'; hasnt $T/usb/Overlays; expect ""; finish; }
t_ovfail() { stick ovfail; mkdir -p $T/usb/Overlays/Crash.png.new; cp $P/solid.png $T/usb/Overlays/Crash.png; run "$O,ok,ok,ok,ok,shot=told,ok,back,back"; way $'old and new overlay\npopup: The overlay could not be written\nold and new overlay\nlist: Overlay for\npopup: Crash Bandicoot | A picture'; same $T/usb/Overlays/Crash.png $P/solid.png; expect ""; finish; }
t_ovoff() { stick ovoff; export FAKE_MODE=offline; run "$O,ok,shot=told,ok,back"; way $'list: Your games\npopup: No connection\nlist: Your games\nmenu | Overlays'; expect ""; finish; }
t_ovfound() { stick ovfound; sed -i /overlays=/d $APP/settings.txt	# an App set up before there were overlays: the folder is found by its name
	run "$O,ok,shot=pictures,back,back"; way $'list: Your games\nlist: Overlay for Crash Bandicoot | Crash\nlist: Your games\nmenu | Overlays'; grep -q "overlays=$D/over-folder-0001	Overlays" $APP/settings.txt && grep -q "covers=$D/pics-folder-0001	Covers" $APP/settings.txt || fail settings; finish; }
t_ovnogames() { begin ovnogames; run "$O,shot=none,ok,down,back"; way $'menu | Overlays\nlist: Your games  -  0\nmenu | Overlays'; finish; }
t_ovcover() { stick ovcover	# Covers, Overlays and Covers again in one run: each with its own pictures
	run "$C,ok,ok,wait=900,back,back,back,right,ok,ok,ok,ok,ok,back,left,ok,wait=300,shot=covers,ok,ok,ok,shot=change,ok,ok"; [ "$(ls $T/usb/Overlays)" = Crash.png ] || fail Overlays; same $T/usb/Overlays/Crash.png $P/frame.png; same "$G/$CRASH.png" $P/red.png; expect "< ./$CRASH.jpg|> ./$CRASH.png|"; finish; }

# ---------------------------------------------------------------- Memory Cards
M="right,ok"; OPEN="$M,down*2,ok"; OWN='!SaveStates/Crash/memcards/card1.mcd'; SET='!MemCards/Shared/card1.mcd'
t_copy() { stick copy	# a 3-block save copied, written on leaving; done: the cards again
	run "$M,wait=300,shot=mine,down*2,wait=300,ok,shot=menu,ok,wait=900,shot=drive,ok,shot=editor,down,square,shot=copied,back,shot=write,up*2,ok,shot=done,ok,wait=300,shot=after,ok,shot=menu2,back,back,back"
	way $'list: Your memory cards  -  9 | Crash\npopup: Card: Crash Bandicoot | Copy\nlist: Saves for Crash Bandicoot | Crash\neditor\nwarning: Write the changes to your card? | Go on editing\nwarning: Write the changes to your card? | Throw\nwarning: Write the changes to your card? | Write\npopup: Your card is written\nlist: Your memory cards  -  9 | Crash\npopup: Card: Crash Bandicoot | Copy\nlist: Your memory cards  -  9 | Crash\nmenu | Memory Cards'
	only "$OWN"; [ "$(saves "$G/$OWN" | cut -d' ' -f1,2 | tr '\n' '|')" = "SCUS-94900CRASH01 1|SLUS-00005RAYMAN 3|" ] || fail "saves"; same "$APP/kept-cards/game - Crash/000001.mcd" $K/mine-crash.mcd; finish; }
t_same() { stick same; run "$OPEN,ok,ok,square,shot=ask,ok,square,up,ok,square,shot=already,ok,back,up*2,ok,ok"; only "$OWN"; [ "$(saves "$G/$OWN")" = "$(saves $K/drive-crash.mcd | grep CRASH01)" ] || fail "saves"; said "The same save is on your card already"; finish; }
t_delsave() { stick delsave	# deleted on the left, and thrown away: gone from the editor too; then again, and written
	run "$OPEN,ok,ok,left*3,triangle,shot=ask,up,ok,back,up,ok,ok,shot=asbefore,back,back,back"; way $'warning: Write the changes to your card? | Throw\nlist: Saves for\neditor\nlist: Saves for\npopup: Card: Crash\nlist: Your memory'; expect ""
	run "$OPEN,ok,ok,left*3,triangle,up,ok,back,up*2,ok,ok"; only "$OWN"; sameSaves "$G/$OWN" $K/empty.mcd; finish; }
t_readonly() { stick readonly; run "$OPEN,ok,ok,triangle,shot=told,ok,select,ok,left,square,ok,right,down,square,ok,shot=over,up,ok,back,back,back"; expect ""; said "never changed here"; said "Copying goes from"; way $'warning: Start over? | Yes\neditor\nlist: Saves for\npopup: Card\nlist: Your memory'; finish; }
t_full() { stick full; run "$M,ok,ok,down*2,ok,down,square,shot=told,ok,left*3,select,back"; said "Not enough room"; expect ""; finish; }
t_two() { stick two	# saves of two Drive cards, one after the other; Back from the list asks too, and goes on in the list
	run "$OPEN,ok,ok,down,square,start,back,shot=ask,ok,down*2,ok,down*4,square,shot=both,back,up*2,ok,ok"; only "$OWN"; [ "$(saves "$G/$OWN" | wc -l)" = 3 ] || fail "not 3 saves"
	grep -A1 "warning: Write the changes to your card? | Go on" $T/way | grep -q "list: Saves for Crash Bandicoot | Crash" || fail "not in the list again"; finish; }
t_whole() { stick whole	# a whole card: No first, then Yes; then undone
	run "$OPEN,down,ok,ok,shot=compare,ok,shot=ask,ok,ok,up,ok,shot=done,ok,shot=list,ok,shot=menu,up,ok,shot=undo,up,ok,shot=undone,ok,shot=after,back"
	way $'warning: Replace the whole memory card? | No\nold and new card\nwarning: Replace the whole memory card? | No\nwarning: Replace the whole memory card? | Yes\npopup: Your card is written\nlist: Your memory cards  -  9 | Crash\npopup: Card: Crash Bandicoot | Copy\npopup: Card: Crash Bandicoot | Undo\nwarning: Undo the last change? | No\nwarning: Undo the last change? | Yes\npopup: The card is back\nlist: Your memory cards  -  9 | Crash\nmenu | Memory'
	expect ""; same "$G/$OWN" $K/mine-crash.mcd; same "$APP/kept-cards/game - Crash/000002.mcd" $K/drive-crash.mcd; finish; }
t_repcard() { stick repcard; F='!SaveStates/FF7/memcards/card1.mcd'; run "$M,down*3,ok,down,ok,ok,ok,up,ok,ok"; expect "< ./$F|> ./$F|"; same "$G/$F" $K/drive-ff7.mcd
	run "$M,down*3,ok,down,ok,ok,ok,shot=same,ok,back,back"; way $'old and new card\npopup: Your card is the same\nlist: New card for\npopup: Card\nlist: Your memory cards'; same "$G/$F" $K/drive-ff7.mcd; finish; }	# the same once more: another Drive card is wanted
t_shared() { stick shared; run "$M,up*3,wait=300,shot=games,ok,down,ok,ok,shot=compare,ok,shot=ask,up,ok,ok,wait=300,shot=after"; only "$SET"; [ "$(stat -c %s "$G/$SET")" = 131072 ] || fail "size"; sameSaves "$G/$SET" $K/drive.gme; finish; }
t_badcards() { stick badcards	# no card, the page of the daily limit, one that never comes
	run "$OPEN,ok,down*4,ok,shot=nocard,ok,down,ok,shot=quota,ok,down,ok,900!shot=wait,300!back,back,back,back"; expect ""; said "It is not a memory card"; said "could not be downloaded"; way $'popup: This memory card could not\nlist: Saves for Crash Bandicoot | Quota\nlist: Saves for Crash Bandicoot | Slow\npopup: Card: Crash\nlist: Your memory\nmenu | Memory'; finish; }
t_brokencard() { stick brokencard; run "$OPEN,ok,up*2,ok,square,shot=told,ok,back,back"; expect ""; said "damaged: it cannot be copied"; finish; }
t_odd() { stick odd; run "$M,up*5,wait=300,shot=list,ok,up,ok,shot=told,ok,ok,l2,ok,ok,up,ok,ok"; said "only a whole card can take its place"; way $'old and new card\nwarning: Replace the whole memory card? | No\nwarning: Replace the whole memory card? | Yes\npopup: Your card is written\nlist: Your memory cards  -  9 | Odd'; have "$G/!SaveStates/Odd/memcards/card1.mcd.damaged"; finish; }
t_crashed() { stick crashed; echo x > "$G/!SaveStates/memcard-swap.txt"; sums > $T/before; run "$M,shot=told,ok,down*2,ok,ok,ok,back,back"; expect ""; said "did not end well"; way $'popup: The last game did not\npopup: Card: Crash Bandicoot | Copy\nlist: Your memory\nmenu | Memory'; finish; }
t_failcard() { stick failcard; mkdir "$G/$OWN.new"; run "$OPEN,down,ok,ok,ok,up,ok,shot=told,ok,back,back"; expect ""; way $'popup: The card could not be written\nold and new card\nlist: New card for\npopup: Card: Crash'; finish; }
t_cardoff() { stick cardoff; export FAKE_MODE=offline; run "$OPEN,ok,shot=told,ok,back,back"; expect ""; way $'popup: No connection\npopup: Card: Crash Bandicoot | Copy\nlist: Your memory\nmenu | Memory'; finish; }
t_filter() { stick filter; run "$M,square,shot=only,square,back,ok,shot=left"; expect ""; finish; }
t_filterempty() { stick filterempty	# only the cards with saves: one emptied stays in its place, to be seen, until another card is opened
	run "$M,square,down*2,ok,ok,down,ok,left*3,triangle,up,ok,back,up*2,ok,ok,shot=emptied,down,ok,back,shot=list"; expect "< ./$OWN|> ./$OWN|"; way $'popup: Your card is written\nlist: Memory cards with saves  -  6 | Crash\nlist: Memory cards with saves  -  6\npopup: \nlist: Memory cards with saves  -  5'; finish; }
t_nofolder() { stick nofolder; sed -i "/cards=/d; s/main-folder-0001/odd0-folder-0001/" $APP/settings.txt; echo $D/odd0-folder-0001 > $APP/folder.txt; run "$M,shot=ask,ok,shot=settings,ok,ok,back,shot=goeson,back"; way $'menu | Memory Cards\npopup: The Memory Cards folder is not chosen\nSettings | Memory Cards\nlist: Memory Cards folder  -  choose one\nSettings | Memory Cards\nlist: Your memory cards\nmenu | Memory Cards'; finish; }
t_oldcopies() { stick oldcopies; mkdir -p "$T/usb/Apps/g-drive-cards/kept-cards/game - Crash"; cp $K/drive-crash.mcd "$T/usb/Apps/g-drive-cards/kept-cards/game - Crash/000001.mcd"	# those of the App before: undone here
	run "$OPEN,shot=menu,up,ok,up,ok,ok"; only "$OWN"; same "$G/$OWN" $K/drive-crash.mcd; have "$T/usb/Apps/g-drive-cards/kept-cards/game - Crash/000001.mcd"; hasnt $APP/kept-cards.new; finish; }
# names that do not fit: the one chosen slides, the others stand, all stand under a popup; back at the row it starts afresh
t_long() { begin long; choices long-folder-0001
	run "ok,shot=a,wait=2500,shot=b,wait=700,shot=c,down,shot=d,wait=2600,shot=e,up,shot=f,ok,3300!shot=g,300!shot=h,200!back,shot=i,1700!shot=j,ok,back,back"
	band a b 176 226 other 832; band b c 176 226 other 832; band a c 228 640 same 832; band d e 176 226 same 832; band d e 228 278 other 832; band d e 280 640 same 832; band a f 176 226 same 832
	band g h 236 290 other; band i j 180 270 same; finish; }
t_long2() { stick long2; choices long-folder-0001; sed -i "s#pics-folder-0001#long-folder-0002#" $APP/settings.txt; sed -i 's/^games=.*/games=https:\/\/drive.google.com\/drive\/folders\/long-folder-0001\tGames with names that do not fit anywhere at all, not even in Settings/' $APP/settings.txt
	sed -i 's/^Title=.*/Title=Crash Bandicoot and the very long title that somebody gave it in the Game Manager of AutoBleem, to see what comes of it (USA)/' $G/Crash/Game.ini
	run "$C,wait=2500,shot=a,wait=500,shot=b,ok,shot=title,wait=2500,shot=title2,ok,down,wait=2500,shot=tag,wait=500,shot=tag2,ok,wait=2500,shot=change,wait=500,shot=change2,back,back,back,back,left,ok,shot=card,wait=2500,shot=card2,back,right*3,ok,down,shot=set,wait=2500,shot=set2,back,back"
	band a b 176 226 other; band title title2 176 640 other; band tag tag2 176 640 other; band change change2 128 170 other; band set set2 220 310 other; finish; }
# all of it in one run, each list as it was left
t_tour() { stick tour; run "ok,down*2,back,right,ok,down*2,ok,ok,back,back,back,right,ok,down*3,ok,ok,back,back,back,right*2,ok,down,back,left*4,ok,shot=games,back,right,ok,shot=cards,back,right,ok,shot=covers,back,back"
	way $'list: Games  -  14 games, 1 in the console | Homebrew 01\nmenu | Games\nmenu | Memory Cards\nlist: Your memory cards  -  9 | Crash\nmenu | Memory Cards\nmenu | Covers\nlist: Your games  -  7 | Rayman\nmenu | Covers'; [ $(grep -c "id=game-folder-0001" $T/calls.txt) = 1 ] || fail "read twice"; finish; }

# ---------------------------------------------------------------- the console's own games
full() { FULL=-full; stick $1; }
t_consgames() { full consgames	# in Games they are only shown, after those of Drive: not downloaded, not marked
	run "ok,shot=list,up*20,shot=console,triangle,ok,shot=told,ok,square,ok,l1*2,square,shot=marked,select,back"; said "14 games, 20 in the console | Battle Arena Toshinden™ | Console | Built-in"
	way $'popup: It is one of the console\'s own games\nlist: Games  -  14 games, 20 in the console | Battle Arena\nlist: Games  -  14 games, 20 in the console | Homebrew 04\nlist: Games  -  14 games, 20 in the console | Crash Bandicoot (USA) |  | Not downloaded\nlist: Games  -  1 marked | Crash Bandicoot (USA) |  | Marked\nlist: Games  -  14 games, 20 in the console | Crash Bandicoot (USA)\nmenu | Games'; expect ""; finish; }
t_groups() { full groups	# not finished, not downloaded, in Games, the console's: each by title. One that comes into Games goes to those, and the list with it
	mkdir "$G/Homebrew 02" "$G/Spyro the Dragon (USA)"; mkdir -p "$APP/downloads/fast-game-00003"; printf 'MComprHD%.0s' {1..100} > "$APP/downloads/fast-game-00003/Homebrew 03.chd.part"
	run "ok,shot=top,down*2,r1,shot=middle,down*3,shot=there,down,shot=console,l2,back"; L="list: Games  -  14 games, 20 in the console |"; sed "s/^list: Games  -  14 games, 20 in the console |/L/" $T/way | cut -c1-40 | tr '\n' ';' >> $T/log.all
	way "$L Homebrew 03 |  | Unfinished"$'\n'"$L Crash Bandicoot (USA) |  | Not"$'\n'"$L Final Fantasy VII (USA) |  | Not"$'\n'"$L Tomb Raider (Europe) |  | Not"$'\n'"$L Homebrew 02 | USB | In Games"$'\n'"$L Spyro the Dragon (USA) | USB | In Games"$'\n'"$L Battle Arena Toshinden™ | Console"$'\n'"$L Cool Boarders 2 | Console"$'\n'"$L Battle Arena"$'\nmenu | Games'
	run "ok,ok,shot=told,ok,shot=moved,up,back,ok,shot=again,back"; way "popup: Downloaded"$'\n'"$L Homebrew 03 | USB | In Games"$'\n'"$L Homebrew 02 | USB"$'\nmenu | Games\n'"$L Homebrew 02 | USB"$'\nmenu | Games'; hasnt "$APP/downloads/fast-game-00003"
	rm -r "$G/Homebrew 0"* "$G/Spyro the Dragon (USA)"; mkdir "$G/Tomb Raider (Europe)"	# R2: the T of the next group is a letter of its own
	run "ok,up*22,r2,r2,back"; way "$L Tekken 3 (USA) |  | Not"$'\n'"$L Tomb Raider (Europe) | USB"$'\n'"$L Battle Arena"$'\nmenu | Games'; finish; }
asown() { (cd $T/gaadata; md5sum */*) | cmp -s - $T/own || fail "not the console's covers"; grep -q " $T/gaadata/" /proc/mounts && fail "still laid over"; [ -z "$(ls $T/laid 2>/dev/null)" ] || fail "left in RAM"; }
FF=SCUS-94163.png	# Final Fantasy VII of the console: the row after the stick's
t_conscover() { full conscover	# a JPEG of Drive; the console off and on; no cover; its own again
	X="$C,down*9,ok"; mkdir $T/x; run "$X,wait=300,shot=source,ok,ok,shot=change,ok,shot=told,ok,shot=list"; way $'list: Your games  -  26 | Final\npopup: Final Fantasy® VII | A picture\nlist: Cover for\nold and new cover\npopup: Done\nlist: Your games  -  26 | Final'
	expect ""; [ "$(ls $APP/console-covers)" = $FF ] || fail console-covers; file $APP/console-covers/$FF | grep -q "PNG image" || fail "no PNG"; same $T/gaadata/4/$FF $APP/console-covers/$FF; [ $(grep -c " $T/gaadata/" /proc/mounts) = 1 ] || fail mounts; diff -r $A/extension $T/usb/Extensions/console-covers || fail extension
	bare; asown; sh -c "AB_GAADATA=$T/gaadata AB_COVERS_RAM=$T/laid exec sh $APP/console-covers.sh" || fail script; same $T/gaadata/4/$FF $APP/console-covers/$FF
	cp $APP/console-covers/$FF $T/x/; run "$C,down*9,ok,up*2,ok,shot=sure,up,ok,shot=none,ok,shot=after"; expect ""; same $T/gaadata/4/$FF $APP/console-covers/$FF; cmp -s $T/x/$FF $T/gaadata/4/$FF && fail "the cover before"
	run "$C,down*9,ok,up,ok,up,ok,shot=back,ok,ok,up,shot=again,back"; way $'popup: Put the console\'s cover back? The one it has is deleted | Yes\npopup: Done - the console\'s cover is back after you leave the App | OK\nlist: Your games  -  26 | Final\npopup: Final Fantasy® VII | A picture\npopup: Final Fantasy® VII | No cover\nlist: Your games  -  26 | Final'; hasnt $APP/console-covers/$FF; asown; expect ""; finish; }
t_consbig() { full consbig; run "$C,up*2,l2,wait=300,shot=twins,back"; rm $T/usb/Extensions -r; run "$C,down*8,ok,down,ok,ok,ok,ok"; have $APP/console-covers/SCES-00008.png; same $T/gaadata/3/SCES-00008.png $APP/console-covers/SCES-00008.png; hasnt $T/usb/Extensions; expect ""	# from AutoBleem's database; an AutoBleem without extensions
	finish; }
t_consfail() { full consfail; rm -f $T/gaadata/4/$FF; (cd $T/gaadata; md5sum */*) > $T/own; run "$C,down*9,ok,ok,ok,ok,shot=told,ok"; way $'popup: The choice is saved, but the console did not let the App show it | OK\nlist: Your games'; asown; have $APP/console-covers/$FF; finish; }
t_consover() { full consover; run "$O,down*9,ok,ok,shot=change,ok,ok,shot=list"; overlays "Final Fantasy VII.png|"; ovcfg 4 "ab_ovl_on = 1|ab_overlay = Final Fantasy VII.png|"; expect ""; run "$O,up*7,wait=300,shot=names,ok,ok,ok,ok"; ls $T/usb/Overlays >> $T/log.all; run "$O,down*9,ok,down,ok,up,ok,ok"; hasnt "$T/usb/Overlays/Final Fantasy VII.png"; hasnt "$G/!SaveStates/4/pcsx.overlay.cfg"; finish; }
t_conscards() { full conscards; F='!SaveStates/1/memcards/card1.mcd'; run "$M,wait=300,shot=list,down*8,wait=300,shot=first,ok,down,ok,ok,ok,up,ok,ok"; way $'warning: Replace the whole memory card? | Yes, replace the whole card\npopup: Your card is written. Now start the game afresh: its resume point may not know it | OK\nlist: Your memory cards  -  28 | Battle Arena'; said "list: Your memory cards  -  28"; expect "> ./$F|"; [ "$(stat -c %s "$G/$F")" = 131072 ] || fail size; finish; }

# ---------------------------------------------------------------- the parts on their own
u_games() { S=u_games; rm -rf /tmp/u1; mkdir -p /tmp/u1 && cd /tmp/u1 && g++ $F -w -std=c++14 $SRC/test_games.cpp /tmp/obj-host/drive.o /tmp/obj-host/drivegames.o /tmp/obj-host/drivefiles.o -o ug && echo "  units, games: $(setarch -R ./ug 2>&1)"; }
u_covers() { S=u_covers; rm -rf /tmp/u2; mkdir -p /tmp/u2 && cd /tmp/u2 && g++ $F -w -std=c++14 $SRC/test_covers.cpp /tmp/obj-host/{drive,drivefiles,usbgames,consolegames,coversdb,sqlite}.o -o uc && echo "  units, covers: $(setarch -R ./uc $P /tmp/bases 2>&1)"; }
# (AutoBleem's own reader, without .chd, is the judge)
u_disc() { S=u_disc; local I="-I/ab2/include -I/ab2/third_party/plog -I/ab2/src/engine -DABLEEM_NO_CHD" f; rm -rf /tmp/u4; mkdir -p /tmp/u4 && cd /tmp/u4; for f in serial_scanner iso_directory strings md5 filesystem; do g++ -w -std=c++17 $I -c /ab2/src/engine/$f.cpp & done; wait
	g++ $F -w -std=c++17 $I $SRC/test_disc.cpp /tmp/obj-host/disc.o *.o -o ud -no-pie -Wl,--unresolved-symbols=ignore-all && echo "  units, disc numbers: $(setarch -R ./ud $DISCS 2>&1)"; }
u_keys() { S=u_keys; mkdir -p /tmp/u3 && gcc $F -w $SRC/test_keys.c /tmp/obj-host/common.o -o /tmp/u3/uk $(sdl2-config --cflags) $(sdl2-config --libs) -lSDL2_image -lm -Wl,--unresolved-symbols=ignore-all -no-pie && echo "  units, keyboard: $(setarch -R /tmp/u3/uk $A/font.ttf 2>&1)"; }
u_cards() { S=units; usb; games; rm -rf $G/Zero/Game.ini; game Zero "Zero Divide" Zero SLUS-00594 Gone; echo "  units, cards: $(setarch -R /tmp/ab2 units $K $T/usb 2>&1 | grep -v console:)"; }

# ---------------------------------------------------------------- everything they need, made once in a container
F="-fsanitize=address,undefined -g"
sed 's/\r$//' $SRC/fake_fetch.py > /tmp/fetch; chmod +x /tmp/fetch; rm -f /tmp/gdrive; cp /work/out/gdrive-host /tmp/gdrive || exit 1
# ARM=1: the console's own program with the libraries of the build image, where the machine can run it (binfmt)
[ -z "$ARM" ] || { L=/opt/psc/sysroot; rm -f /tmp/gdrive; printf "#!/bin/sh\nexec $L/lib/ld-linux-armhf.so.3 --library-path /opt/psc/sdl2/lib:$L/lib/arm-linux-gnueabihf:$L/usr/arm-linux-gnueabihf/lib:$L/usr/lib/arm-linux-gnueabihf /work/out/gdrive \"\$@\"\n" > /tmp/gdrive; chmod +x /tmp/gdrive; OUT=/work/out/test-arm; }
if [ ! -e /tmp/ready ]; then
	mkdir -p $P /tmp/stub/ableem/engine; cp /ab2res/memcard/card1.mcd /tmp/
	( gcc $SRC/make_pictures.c -o /tmp/make_pictures $(sdl2-config --cflags --libs) -lSDL2_image && /tmp/make_pictures $P && python3 $SRC/make_bases.py $P /tmp/bases ) &
	python3 $SRC/make_cards.py $K &
	cp /ab2res/internal.db /tmp/internal-full.db; cp /ab2res/internal.db /tmp/internal.db
	python3 - <<'PY' &
import sqlite3
for name in "/tmp/internal", "/tmp/internal-full":
    d = sqlite3.connect(name + ".db")
    if name == "/tmp/internal": d.execute("delete from GAME where GAME_ID<>9"); d.execute("delete from DISC where GAME_ID<>9"); d.commit()
    open(name + ".txt", "w").writelines("%d|%s\n" % r for r in d.execute("select GAME_ID, BASENAME from DISC where DISC_NUMBER=1"))
d = sqlite3.connect("/tmp/big.db"); d.execute("create table GAME (GAME_ID integer primary key, GAME_TITLE_STRING text, P text)"); d.execute("create table DISC (GAME_ID integer, DISC_NUMBER integer, BASENAME text)")
d.executemany("insert into GAME values (?,?,?)", [(i, f"Game number {i}", "x" * (i % 300)) for i in range(1, 4000)]); d.executemany("insert into DISC values (?,1,?)", [(i, f"SLUS-{i:05}") for i in range(1, 4000)]); d.commit()
PY
	cat > /tmp/png.py <<'PY'
import sys, glob, os, zlib, struct
for p in glob.glob(sys.argv[1] + "/*.bmp"):
    b = open(p, "rb").read(); off, = struct.unpack("<I", b[10:14]); w, h = struct.unpack("<ii", b[18:26]); H = abs(h); rows = []
    for y in range(0, H):
        r = b[off + (y if h < 0 else H - 1 - y) * w * 4:][:w * 4]; o = bytearray(w * 3)
        o[0::3] = r[2::4]; o[1::3] = r[1::4]; o[2::3] = r[0::4]; rows.append(b"\0" + bytes(o))
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(p[:-3] + "png", "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, H, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(b"".join(rows), 1)) + c(b"IEND", b""))
PY
	printf '#include <string>\n#include <fstream>\nnamespace ableem { struct DirEntry { static bool checkWritable(std::ofstream &f, const std::string &) { return f.good(); } }; }\n' > /tmp/stub/ableem/engine/filesystem.h
	printf '#include <iostream>\nstatic std::ostream ab2null(nullptr);\n#define PLOG_WARNING ab2null\n#define PLOG_INFO ab2null\n' > /tmp/stub/ableem/engine/log.h
	cp /ab2/src/engine/memcard_image.cpp /tmp/; g++ $F -std=c++17 -I/tmp/stub -I/ab2/include -c /tmp/memcard_image.cpp -o /tmp/mi.o & g++ $F -std=c++17 -I/ab2/include -c $SRC/ab2.cpp -o /tmp/ab2.o &
	wait; g++ $F /tmp/ab2.o /tmp/mi.o /tmp/obj-host/card.o /tmp/obj-host/stock.o /tmp/obj-host/consolegames.o -o /tmp/ab2 || exit 1
	touch /tmp/ready
fi
mkdir -p $OUT; N=0
[ $# -gt 0 ] || set -- $(declare -F | sed -n 's/^declare -f \(t_\|u_\)/\1/p')
for s in "$@"; do while [ $(jobs -rp | wc -l) -ge 10 ]; do wait -n; done; ( $s ) & done; wait

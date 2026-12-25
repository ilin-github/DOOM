#!/bin/sh
#
# Build DOOM from the code that is checked out now, then start it.
# Double-click this file in Finder, or run it from a terminal:
#
#     ./play.command [game options, see linuxdoom-1.10/README.macos]

start=$PWD
cd "$(dirname "$0")/linuxdoom-1.10" || exit 1

# The game runs in linuxdoom-1.10, where the savegames are. Make the names
#  of files given as options work from there too.
for arg
do
    shift
    case $arg in
	/*)	;;
	*)	[ -f "$start/$arg" ] && arg=$start/$arg ;;
    esac
    set -- "$@" "$arg"
done

make || exit 1

# The game finds WADs in these places by itself. If there are none, use a
#  Freedoom folder in or next to the repository.
if [ -z "$DOOMWADDIR" ] &&
   ! ls . "$HOME/Library/Application Support/DOOM" 2>/dev/null |
     grep -Eq '^(doom2f?|doomu|doom1?|tnt|plutonia|freedoom[12])\.wad$'
then
    for wad in ../freedoom*/freedoom2.wad ../freedoom*/*/freedoom2.wad \
	       ../../freedoom*/freedoom2.wad ../../freedoom*/*/freedoom2.wad
    do
	if [ -f "$wad" ]
	then
	    DOOMWADDIR=$(dirname "$wad")
	    export DOOMWADDIR
	    break
	fi
    done
fi

exec ./build/doom "$@"

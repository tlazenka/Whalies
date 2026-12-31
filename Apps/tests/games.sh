#!/bin/sh
# Plays the desks, Gray Whale and the stadium on the platform of the apps, each from a script: make test-apps
#
#     sh Apps/tests/games.sh DESKS STADIUM WHALE  the folders in which they were built with -DPLATFORM=UIKit
#
# A script says what somebody does, and which colour is to be seen then. The GPU, which draws into memory, ends a game that asks for something
# that Metal would refuse. The pictures are in build/apps/shots.
set -eu
cd "$(dirname "$0")/../.."
ROOT=$(pwd)
SCRIPTS=$ROOT/Apps/tests/scripts
SHOTS=$ROOT/build/apps/shots
rm -rf "$SHOTS"
mkdir -p "$SHOTS"

# play SCRIPT VIEW PROGRAM OPTION...
play() {
    name=$1 view=$2
    shift 2
    if ! HOST_VIEW=$view HOST_SCRIPT=$SCRIPTS/$name.txt HOST_SHOTS=$SHOTS HOST_BARS=59,0,34,0 "$@" > "$SHOTS/$name.log" 2>&1; then
        grep -v "^INFO" "$SHOTS/$name.log" >&2 || true
        echo "$name: what is to be seen there isn't, or the game has ended: $SHOTS/$name.log" >&2
        exit 1
    fi
    echo "$name: as its script says"
}

play desks 393x852@3 "$1/whaley-ada" --mute --log "$SHOTS/desks.sqlite"
(export HOST_ENDS=1 FOSSIL="$ROOT/Ada/tests/fossil.sh" CHECKPOINTS="$SHOTS/timeline.fossil"
 play timeline 1080x720@1 "$1/whaley-ada" --mute --log "$SHOTS/timeline.sqlite")
play games 390x844@1 "$1/whaley-ada" --mute --user Whaley --log "$SHOTS/games.sqlite"
play whale 393x852@3 "$3/gray-whale-c-raylib" --mute --save "$SHOTS/whale.sav"
play stadium 390x844@2 "$2/whale-clooney" --sound off --preferences none --assets "$ROOT/Whale-Clooney/Assets"

# In the background Gray Whale saves the game, as nobody comes back to an app for certain.
[ -s "$SHOTS/whale.sav" ] || { echo "whale: the game wasn't saved" >&2; exit 1; }

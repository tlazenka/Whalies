#!/usr/bin/env bash
# Builds the raylib games as apps, unsigned: for an iPhone, for a Mac with Catalyst, and the one on ObjFW for a Mac alone. Then it checks that what
# they show and play is in them: make test-xcode
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "$(uname -s)" != Darwin ]] || ! command -v xcodebuild >/dev/null; then
    echo "The apps take a Mac with Xcode." >&2
    exit 2
fi
build() {
    echo "$1 for $2"
    xcodebuild -quiet -project Whaley.xcodeproj -scheme "$1" -configuration Release -destination "$2" \
        -derivedDataPath build/xcode CODE_SIGNING_ALLOWED=NO build
}
for game in WhaleyRaylib WhaleyAda WhaleyClooney; do
    build "$game" "generic/platform=iOS"
    build "$game" "generic/platform=macOS,variant=Mac Catalyst"
done
build Whaley2010ObjFW "platform=macOS"

# Assets is a synchronized folder: the project doesn't list what is in it, and Xcode decides what becomes of a file. An app for a phone has no
# folder for it.
APPS=build/xcode/Build/Products
has() {
    [[ -e "$APPS/$1/$2" ]] || { echo "$1 is without $2." >&2; exit 1; }
}
for file in Assets/*; do
    has Release-iphoneos/WhaleyRaylib.app "${file##*/}"
    has Release-maccatalyst/WhaleyRaylib.app/Contents/Resources "${file##*/}"
    has Release/Whaley2010ObjFW.app/Contents/Resources "${file##*/}"
done
for file in billboard field mascots phone shapes whaley/level1.png whaley/jump01.wav; do
    has Release-iphoneos/WhaleyClooney.app "$file"
    has Release-maccatalyst/WhaleyClooney.app/Contents/Resources "$file"
done
# raylib reads these pictures itself, so they have to be what they are in the repository. Xcode has a format of its own for a phone.
for game in WhaleyRaylib WhaleyAda; do
    cmp Assets/level1.png "$APPS/Release-iphoneos/$game.app/level1.png"
done
# What Ada shows is in the program itself, and not beside it. The billboard of WhaleyClooney leads to her.
for game in WhaleyRaylib WhaleyAda WhaleyClooney; do
    for app in "Release-iphoneos/$game.app" "Release-maccatalyst/$game.app/Contents/Resources"; do
        [[ ! -e "$APPS/$app/whaley.json" ]] || { echo "$app has Ada's documents beside it." >&2; exit 1; }
    done
done
echo "The apps are in $APPS."

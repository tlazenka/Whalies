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
for file in field mascots phone shapes whaley/level1.png whaley/jump01.wav; do
    has Release-iphoneos/WhaleyClooney.app "$file"
    has Release-maccatalyst/WhaleyClooney.app/Contents/Resources "$file"
done
# Whaley's desk has two games: Gray Whale, with its sounds and its music, and the ride, with what the stadium is made of.
for file in level1.png whaley-expressions.png jump01.wav knock.mp3 A.mp3 B.mp3 field mascots phone shapes; do
    has Release-iphoneos/WhaleyAda.app "$file"
    has Release-maccatalyst/WhaleyAda.app/Contents/Resources "$file"
done
# The App Store asks for the icon in these two sizes, and for its name in Info.plist.
for game in WhaleyRaylib WhaleyAda WhaleyClooney; do
    for icon in AppIcon60x60@2x.png AppIcon76x76@2x~ipad.png; do
        has "Release-iphoneos/$game.app" "$icon"
    done
    for icons in CFBundleIcons CFBundleIcons~ipad; do
        name=$(/usr/libexec/PlistBuddy -c "Print :$icons:CFBundlePrimaryIcon:CFBundleIconName" "$APPS/Release-iphoneos/$game.app/Info.plist")
        [[ "$name" == AppIcon ]] || { echo "$game has no icon by the name of AppIcon in $icons." >&2; exit 1; }
    done
done
# raylib reads these pictures itself, so they have to be what they are in the repository. Xcode has a format of its own for a phone.
for game in WhaleyRaylib WhaleyAda; do
    cmp Assets/level1.png "$APPS/Release-iphoneos/$game.app/level1.png"
done
# On a Mac the desks have Fossil with them, as a program of its own, which starts here and says what it is. A phone couldn't start it.
FOSSIL="$APPS/Release-maccatalyst/WhaleyAda.app/Contents/MacOS/fossil"
"$FOSSIL" version
codesign --verify --strict "$FOSSIL"
[[ ! -e "$APPS/Release-iphoneos/WhaleyAda.app/fossil" ]] || { echo "WhaleyAda has Fossil on a phone." >&2; exit 1; }
# The libraries in the apps ask for their licences to be there.
for game in WhaleyRaylib WhaleyAda WhaleyClooney; do
    has "Release-iphoneos/$game.app" LICENSE-THIRD-PARTY
    has "Release-maccatalyst/$game.app/Contents/Resources" LICENSE-THIRD-PARTY
done
has Release/Whaley2010ObjFW.app/Contents/Resources LICENSE-THIRD-PARTY
# What Ada shows is in the program itself, and not beside it.
for game in WhaleyRaylib WhaleyAda WhaleyClooney; do
    for app in "Release-iphoneos/$game.app" "Release-maccatalyst/$game.app/Contents/Resources"; do
        [[ ! -e "$APPS/$app/whaley.json" ]] || { echo "$app has Ada's documents beside it." >&2; exit 1; }
    done
done
echo "The apps are in $APPS."

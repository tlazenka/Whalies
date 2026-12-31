#!/bin/sh
# Xcode runs this for WhaleyAda, the app of the desks. On a Mac, Fossil goes into it, as a second program beside that of the app: it is built from
# Vendor/fossil, as fossil.mk beside this file says. An iPhone lets no app start another program, so there it has none.
#
# All that is made is in a folder of Xcode's, and nothing in the repository. That folder has links to what is needed from there, because the rules
# of Fossil take no path with a space in it.
set -eu

into=$SCRIPT_OUTPUT_FILE_0
mkdir -p "$(dirname "$into")"
if [ "$PLATFORM_NAME" != macosx ]; then
    : > "$into"
    exit 0
fi

mkdir -p "$DERIVED_FILE_DIR/fossil"
cd "$DERIVED_FILE_DIR/fossil"
ln -sfn "$SRCROOT/Ada" Ada
ln -sfn "$SRCROOT/Vendor" Vendor
system=-mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET
processors=
for one in $ARCHS; do processors="$processors -arch $one"; done
made=$(echo "for $MACOSX_DEPLOYMENT_TARGET $ARCHS" | tr ' ' -)

# By its environment, Xcode says what the app is for: iOS and a Mac at once. A compiler that builds for a Mac alone takes only one of them.
env -i PATH="$PATH" HOME="$HOME" TMPDIR="${TMPDIR:-/tmp}" DEVELOPER_DIR="${DEVELOPER_DIR:-}" \
    make -s -f Ada/fossil.mk --no-print-directory -j"$(getconf _NPROCESSORS_ONLN)" TO="$made" \
    CC_FOR_BUILD="xcrun --sdk macosx clang $system" CC="xcrun --sdk macosx clang$processors $system"

# It has to be signed before the app is, and by the same identity: "-" is for this Mac alone. A Mac keeps in mind which file a signature was for,
# so this is a new one.
rm -f "$into"
cp "$made/fossil" "$into"
codesign --force --options runtime --timestamp=none --sign "${EXPANDED_CODE_SIGN_IDENTITY:--}" "$into"

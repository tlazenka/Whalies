#!/usr/bin/env bash
# Build and link an unsigned Release iOS archive.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

if [[ "$(uname -s)" != Darwin ]] || ! command -v xcodebuild >/dev/null; then
    echo "This archive check requires macOS with Xcode." >&2
    exit 2
fi

ARCHIVE="$ROOT/.build/Whaley2010AppStoreSmoke.xcarchive"
xcodebuild -project Whaley.xcodeproj -scheme Whaley2010 \
    -configuration Release -destination 'generic/platform=iOS' \
    -derivedDataPath "$ROOT/.build/Whaley2010ArchiveDerivedData" \
    -archivePath "$ARCHIVE" CODE_SIGNING_ALLOWED=NO archive

# Assets is a synchronized folder: the project doesn't list what is in it, and Xcode decides what becomes of a file.
for file in Assets/*; do
    case "${file##*/}" in whaleland-* | whaley-*) continue ;; esac  # the pictures of the 2026 look
    if [[ ! -e "$ARCHIVE/Products/Applications/Whaley2010.app/${file##*/}" ]]; then
        echo "Whaley2010.app is without ${file##*/}." >&2
        exit 1
    fi
done

echo "Whaley2010 Release archive built: $ARCHIVE"

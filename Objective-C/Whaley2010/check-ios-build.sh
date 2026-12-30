#!/usr/bin/env bash
# From WhaleKart: bash Objective-C/Whaley2010/check-ios-build.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
# Catch absent original engine headers before Xcode invokes Clang.
bash Objective-C/Whaley2010/verify-engine.sh
if [[ "$(uname -s)" != "Darwin" ]] || ! command -v xcodebuild >/dev/null; then
  echo "Xcode and the iOS SDK are required to build Whaley2010 (run on macOS)." >&2
  exit 2
fi
xcodebuild \
  -project Whaley.xcodeproj \
  -scheme Whaley2010 \
  -configuration Debug \
  -destination 'generic/platform=iOS Simulator' \
  -derivedDataPath "$ROOT/.build/Whaley2010DerivedData" \
  CODE_SIGNING_ALLOWED=NO \
  build

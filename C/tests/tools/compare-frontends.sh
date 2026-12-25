#!/usr/bin/env bash
# Two builds of gray-whale-c-raylib play two scenarios, and their pictures are compared: does the desktop build (OpenGL)
# draw what the headless one (raylib's software renderer) draws? Needs a display with one pixel per point, real or not.
#
#   xvfb-run -a compare-frontends.sh build/bin/gray-whale-c-raylib build/headless/gray-whale-c-raylib
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
desktop=$1 headless=$2
shots=$(mktemp -d)
trap 'rm -rf "$shots"' EXIT
for look in 2010 2026; do
	for name in level1-death-restart level5-death-restart; do
		mkdir -p "$shots"/{desktop,headless}/$look-$name
		"$desktop" --resources "$root/Assets" --look $look --scale 1 --script "$root/Recordings/scenarios/$name.txt" --shots "$shots/desktop/$look-$name" --shot-every 250
		"$headless" --resources "$root/Assets" --look $look --script "$root/Recordings/scenarios/$name.txt" --shots "$shots/headless/$look-$name" --shot-every 250
		for picture in "$shots/headless/$look-$name"/*.png; do
			python3 "$here/pngdiff.py" "$shots/desktop/$look-$name/$(basename "$picture")" "$picture"
		done
	done
done
echo "the desktop build draws what the headless build draws"

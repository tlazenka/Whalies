#!/bin/sh
# Makes C headers of files, so that they are in a program instead of beside it. CMake and Xcode both use it.
#
#     sh embed.sh FILE HEADER      makes one header, whose name is the symbol's as well: made/notes_json.h has notes_json
#     sh embed.sh                  makes all of them, as Xcode has them for a script phase: header 1 of file 1, and so on
#
# .json, .sql, .txt and .PAS are text, and become a string. An .xcfilelist names texts, one in a line. They become one string, in which
# each comes after a line with its name: "game first-game" is before what is in first-game.txt. Anything else becomes bytes, and
# symbol_size says how many.
set -eu
top=$(dirname "$0")/..

bytes() { od -An -v -tx1 | sed 's/ *\([0-9a-f][0-9a-f]\)/0x\1,/g'; }

texts() {
	while read -r name; do
		case $name in
		'' | '#'*) ;;
		*)
			printf '\ngame %s\n' "$(basename "$name" .txt)"
			cat "$top/${name#'$(SRCROOT)/'}"
			;;
		esac
	done < "$1"
}

header() {
	symbol=$(basename "$2" .h)
	echo "/* $(basename "$1"), as the build has made it. Change that file, not this one. */"
	case $1 in
	*.json | *.sql | *.txt | *.PAS | *.xcfilelist)
		echo "static const unsigned char ${symbol}_bytes[] = {"
		case $1 in
		*.xcfilelist)
			texts "$1" > /dev/null          # stops here if one is missing, which a pipe wouldn't say
			texts "$1" | bytes
			;;
		*) bytes < "$1" ;;
		esac
		echo "0};"
		echo "#define $symbol ((const char *)${symbol}_bytes)"
		;;
	*)
		echo "static const unsigned char $symbol[] = {"
		bytes < "$1"
		echo "};"
		echo "enum { ${symbol}_size = sizeof $symbol };"
		;;
	esac
}

# A file that can't be read leaves no header behind, which would look like one that is done.
one() {
	header "$1" "$2" > "$2.new"
	mv "$2.new" "$2"
}

if [ $# -eq 2 ]; then
	one "$1" "$2"
else
	i=0
	while [ "$i" -lt "$SCRIPT_OUTPUT_FILE_COUNT" ]; do
		eval "one \"\$SCRIPT_INPUT_FILE_$i\" \"\$SCRIPT_OUTPUT_FILE_$i\""
		i=$((i + 1))
	done
fi

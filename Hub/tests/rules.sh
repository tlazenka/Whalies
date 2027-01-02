#!/bin/sh
# Every rule of POTSLOP/SLOP.MD that hub can check is broken here once, in a small repository that is made for it, and hub has to say so.
#
#     sh Hub/tests/rules.sh build/hub/hub

hub=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
top=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/hub.XXXXXX") || exit 1
trap 'rm -rf "$work"' EXIT
good=$work/good at=$work/at n=0 failed=0
unset HUB_SESSION HUB_AGENT
session=https://example.org/session/1

digest() { (sha256sum "$1" 2>/dev/null || shasum -a 256 "$1") | cut -c1-64; }

# ---- a repository that is as POTSLOP/SLOP.MD says ----

mkdir -p "$good/Hub" "$good/POTSLOP" "$good/Game/art" "$good/Vendor/lib" "$good/Ada/lovelace/log" && cd "$good" || exit 1
cp "$top"/Hub/*.sql "$top"/Hub/*.json "$top"/Hub/hub.c Hub
cp "$top/Ada/lovelace/log/eventlog.sql" Ada/lovelace/log
cat > hub.toml <<'EOF'
title    = "A test"
projects = ["Game", "Hub"]
[licence]
MIT             = { allowed = true }
Zlib            = { allowed = true }
"BSD-3-Clause"  = { }
"LGPL-3.0-only" = { allowed = false }
[language]
C   = { version = "C99", licence = "MIT", url = "https://example.org/c", allowed = true }
SQL = { version = "3", licence = "MIT", url = "https://example.org/sql", allowed = true }
[platform]
Ubuntu = { oldest = "24.04", licence = "LicenseRef-Ubuntu", url = "https://ubuntu.com", allowed = true }
[library.lib]
from    = "local"
version = "1.2"
licence = "MIT AND (Zlib OR LGPL-3.0-only)"
url     = "https://example.org/lib"
changed = ["lib.c"]
pinned  = { "Game/CMakeLists.txt" = "lib {version}" }
[library.other]
from    = "platform"
oldest  = "3"
licence = "MIT"
url     = "https://example.org/other"
macOS   = "a disk image, or brew install other other-tools"
Ubuntu  = "apt install other"
[tool.CMake]
oldest  = "3.20"
licence = "BSD-3-Clause"
url     = "https://cmake.org"
Ubuntu  = "apt install cmake"
EOF
cat > Hub/project.toml <<'EOF'
title         = "The hub"
says          = "It is needed for the test."
owns          = ["Hub", "Ada", "Vendor", "hub.toml", "Makefile", "Brewfile", "README.MD", "AGENTS.md", "POTSLOP"]
languages     = ["C", "SQL"]
platforms     = ["Ubuntu"]
tools         = ["CMake"]
[configuration]
make = ["Makefile"]
EOF
cat > Game/project.toml <<'EOF'
title     = "A game"
says      = "Somebody walks."
owns      = ["Game"]
languages = ["C"]
platforms = ["Ubuntu"]
libraries = ["lib", "other"]
[configuration]
cmake = ["Game/CMakeLists.txt"]
[game.Walk]
says   = "C"
make   = "walk"
header = "Game/walk.h"
[game.Fair]
says  = "C"
make  = "fair"
holds = ["Walk"]
[resource.song]
kind    = "asset"
medium  = "music"
title   = "A song"
year    = 1900
basis   = "free"
licence = "public domain"
url     = "https://example.org/song"
archive = "https://web.archive.org/web/2026/https://example.org/song"
files   = ["Game/song.mid"]
says    = "It is played."
[resource.drawing]
kind  = "asset"
medium = "art"
title = "A drawing"
basis = "agent"
paths = ["Game/art"]
says  = "It is seen."
[resource.book]
kind    = "paper"
title   = "A book"
url     = "https://example.org/book"
archive = "https://doi.org/10.1000/1"
says    = "It is read."
EOF
printf '##   make walk   walks\n##   make fair\n' > Makefile
printf '| Walk | C | `make walk` |\n| Fair | C | `make fair` |\n[What is open](POTSLOP/TODO.md)\n[The rules](POTSLOP/SLOP.MD)\n[The texts](POTSLOP/STRINGS.md)\n[For agents](AGENTS.md)\n' > README.MD
echo '[SLOP.MD](POTSLOP/SLOP.MD)' > AGENTS.md
echo 'The rules' > POTSLOP/SLOP.MD
echo 'The texts' > POTSLOP/STRINGS.md
printf '# from Homebrew\nbrew "other"          # says "why"\nbrew "other-tools"\n' > Brewfile
printf 'To do\n\n<!-- From here on it is from the logs: hub sync writes it. -->\n<!-- Up to here. -->\n\nMore\n' > POTSLOP/TODO.md
echo '# lib 1.2' > Game/CMakeLists.txt
echo 'int main(void) { return 0; }' > Game/main.c
echo '/* open, play, close */' > Game/walk.h
echo 'a melody' > Game/song.mid
echo 'a picture' > Game/art/one.png
echo 'as it came' > Vendor/lib/LICENSE
echo 'as it came' > Vendor/lib/lib.c
{ printf '%s  LICENSE\n' "$(digest Vendor/lib/LICENSE)"; printf '%s  lib.c\n' "$(digest Vendor/lib/lib.c)"; } > Vendor/lib/UPSTREAM.sha256
echo 'changed since' > Vendor/lib/lib.c
git init -q . && git config user.name Somebody && git config user.email somebody@example.org && git config commit.gpgsign false
"$hub" sync > /dev/null || exit 1
git add -A && git commit -q -m 'It is as it should be' && git branch -M develop || exit 1

# ---- the tests ----

report() { n=$((n + 1)); if [ "$1" = 0 ]; then echo "ok   $2"; else echo "FAIL $2"; failed=$((failed + 1)); fi; }
fresh() { rm -rf "$at" && cp -R "$good" "$at" && cd "$at" || exit 1; }

# is WHAT STATUS TEXT COMMAND...: the command ends with this status, and says this
is() {
    what=$1 status=$2 text=$3
    shift 3
    said=$("$@" 2>&1 < "${input:-/dev/null}")
    got=$?
    case $said in *"$text"*) found=0 ;; *) found=1 ;; esac
    if [ "$got" = "$status" ] && [ $found = 0 ]; then report 0 "$what"; else report 1 "$what: $got, and not $status with \"$text\":
$said"; fi
}

# breaks WHAT TEXT EDIT: after the edit, check has to end with 1, and say this
breaks() { fresh; eval "$3" || exit 1; is "$1" 1 "$2" "$hub" check; }
# leaves WHAT TEXT EDIT: this is said as well, but nothing is broken
leaves() { fresh; eval "$3" || exit 1; "$hub" sync > /dev/null; is "$1" 0 "$2" "$hub" check; }
# in FILE, this becomes that
swap() { sed "s|$2|$3|" "$1" > "$work/new" && ! cmp -s "$work/new" "$1" && cat "$work/new" > "$1"; }

fresh
is 'a repository that is as it should be' 0 '2 projects with 2 games are as POTSLOP/SLOP.MD says.' "$hub" check
is 'the games are listed' 0 'make walk' "$hub"
is 'nothing is written if nothing has changed' 0 'Every log is what the toml files say.' "$hub" sync
is '... and git sees no change' 0 '' git diff --quiet

# the schemas
breaks 'a key that there is not'          'Game/project.toml:1: titel is not a key'                    'swap Game/project.toml "^title  " "titel  "'
breaks 'a key that is missing'            'title is missing'                                          'swap Game/project.toml "^title  " "titel  "'
breaks 'a value of another type'          'resource.song.year has to be of the type integer'          'swap Game/project.toml "= 1900" "= \"long ago\""'
breaks 'a value that is not in the list'  'resource.song.basis is stolen, and has to be one of free, agent, developer' 'swap Game/project.toml "\"free\"" "\"stolen\""'
breaks 'an address that is none'          'library.lib.url is lib, which is not like'                 'swap hub.toml "\"https://example.org/lib\"" "\"lib\""'
fresh; swap Hub/project.schema.json '"type": "string", "description": "What it is, in a sentence."' '"type": "string", "maxLength": 9'
is 'a word in a schema that hub does not know' 2 "a word that hub doesn't know: maxLength" "$hub" check
fresh; echo 'title =' > hub.toml
is 'a file that is no toml' 2 'hub.toml: ' "$hub" check

# 1 to 5: the hub
breaks '1: a project without a file'      'hub.toml lists the project Other, which has no project.toml'   'swap hub.toml "\"Game\", " "\"Game\", \"Other\", "'
breaks '1: a project that is not listed'  'More/project.toml is there, and hub.toml does not list'    'mkdir More && cp Game/project.toml More'
breaks '1: a library that is not listed'  'the library third is not in hub.toml'                      'swap Game/project.toml "\"other\"" "\"third\""'
breaks '1: a library that nobody uses'    'no project uses the library other'                         'swap Game/project.toml ", \"other\"" ""'
breaks '2: a file of nobody'              'notes.txt belongs to no project'                           'echo > notes.txt'
breaks '2: a configuration that is gone'  'Game/CMakeLists.txt is not there'                          'rm Game/CMakeLists.txt'
breaks '2: one of another kind'           'Game/main.c is no configuration of the kind cmake'         'swap Game/project.toml "Game/CMakeLists.txt" "Game/main.c"'
breaks '2: one that nobody names'         'Game/build.sbt is a configuration that no project names'   'echo > Game/build.sbt'
breaks '2: a game that make does not know' 'the Makefile has no "make run"'                           'swap Game/project.toml "\"walk\"" "\"run\""'
breaks '2: a game that is not in README'  'README.MD does not list Fair'                              'swap README.MD "Fair" "Fun"'
breaks '3: neither local nor platform'    'does not say whether other is local or from the platform'  'swap hub.toml "^from    = \"platform\"" ""'
breaks '3: nobody says how to get it'     'does not say how macOS or Ubuntu gets other'               'swap hub.toml "^Ubuntu  = \"apt install other\"" "" && swap hub.toml "^macOS   = \"a disk.*" ""'
breaks '3: one that the Brewfile lacks'   'the Brewfile does not have other-tools, which hub.toml names for other' 'swap Brewfile "^brew .other-tools.*" ""'
breaks '3: one that only the Brewfile has' 'the Brewfile has third, which hub.toml does not name'     'echo "brew \"third\"" >> Brewfile'
breaks '3: a library without a record'    'Vendor/lib has no UPSTREAM.sha256'                         'rm Vendor/lib/UPSTREAM.sha256'
breaks '3: a file that was changed'       'Vendor/lib/LICENSE is not as it came in'                   'echo >> Vendor/lib/LICENSE'
breaks '3: a file that was put back'      'Vendor/lib/lib.c is listed as changed, and is as it came in' 'echo "as it came" > Vendor/lib/lib.c'
breaks '3: a file that is gone'           'Vendor/lib/LICENSE is missing'                             'rm Vendor/lib/LICENSE'
breaks '3: a file more'                   'Vendor/lib/new.c is not in the record'                     'echo > Vendor/lib/new.c'
breaks '3: a library more'                'Vendor/more/new.c is of no library'                        'mkdir Vendor/more && echo > Vendor/more/new.c'
breaks '4: two versions'                  'Game/CMakeLists.txt does not have "lib 1.2"'               'echo "# lib 1.3" > Game/CMakeLists.txt'
fresh; swap hub.toml '^url     = "https://example.org/lib"' "url = \"https://example.org/lib\"\ncommit = \"$(digest Vendor/lib/LICENSE)\""; "$hub" sync > /dev/null
is '4: the name of a check-in of Fossil'  0 'are as POTSLOP/SLOP.MD says' "$hub" check
breaks '4: one that is cut short'         'which is not like'                                         "swap hub.toml '^url     = \"https://example.org/lib\"' 'url = \"https://example.org/lib\"\ncommit = \"52445a27f1\"'"
breaks '5: a guest without a header'      'Fair holds Walk, which names no header'                    'swap Game/project.toml "^header.*" ""'
breaks '5: a guest that is no game'       'Fair holds Run, which is no game here'                     'swap Game/project.toml "\[\"Walk\"\]" "[\"Run\"]"'

# 6 to 10: the logs
breaks '6: no log'                        'Game/potslop.sqlite, the log, is not there'                'rm Game/potslop.sqlite'
breaks '6: a log that is behind'          'Game: the log is behind the toml files in 1 places'        'swap Game/project.toml "It is read." "It was read."'
breaks '6: a file that is another now'    'Game: the log is behind the toml files in 1 places'        'echo "another melody" > Game/song.mid'
fresh; swap Game/project.toml 'It is read.' 'It was read.'
is '7: whoever works alone is the developer' 0 'Game: 1 changes' "$hub" sync
is '... and the log says so' 0 'developer  resource    The source book is changed: A book, paper.' "$hub" log Game
fresh; swap Game/project.toml 'It is read.' 'It was read.'
is '7: an agent has a session' 2 'begins with https://' env HUB_SESSION=1 "$hub" sync
is '... with an address' 0 'Game: 1 changes' env HUB_SESSION=$session HUB_AGENT=Somebody "$hub" sync
is '... that the log has' 0 "Somebody  $session" "$hub" log Game
is '8: and responds in it' 1 "no log has a response from the session $session" "$hub" check
echo 'This is done.' > "$work/answer"; input=$work/answer
is '... which is recorded' 0 '' env HUB_SESSION=$session "$hub" respond Hub
is '... only for an agent' 2 'a response is what an agent does' "$hub" respond Hub
input=
is '... with something in it' 2 'nothing on the standard input' env HUB_SESSION=$session "$hub" respond Hub
is '... and one log is enough' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
is '9: an agent asks before it adds something' 2 'ask the developer whether Crab should be in the log' env HUB_SESSION=$session "$hub" add Game character Crab
is '... and a yes gives it its name' 0 '' env HUB_SESSION=$session "$hub" add Game character Crab --from drawing --says 'It is in the way.' --confirmed
is '... and its source' 0 'developer  addition    The character Crab is added: It is in the way.' "$hub" log Game
is '... which has to be there' 2 'Game has no source nowhere' "$hub" add Game music Tune --from nowhere --confirmed
is '... and otherwise there is a general line' 0 '' env HUB_SESSION=$session "$hub" add Game behavior --general
is '... without a name' 0 'developer  addition    A behavior is added.' "$hub" log Game
is '... which takes none' 2 'a general line has no name' "$hub" add Game behavior Snap --general
is '... and there are six kinds' 2 'is none of: character, object, environment, behavior, music, art' "$hub" add Game weather Rain --confirmed
swap Game/project.toml '^\[resource.drawing\]' '[resource.sketch]'; HUB_SESSION=$session "$hub" sync > /dev/null
is '... and the source stays' 1 'the character Crab is from drawing, which is no source of the project' "$hub" check
is '... as long as it is there. The developer decides when it goes' 2 'ask the developer whether Crab is to be taken out' "$hub" remove Game character Crab
is '... and it is something that is there' 2 'Game has no character by the name of Shrimp' "$hub" remove Game character Shrimp --confirmed
is '... then it is removed' 0 '' env HUB_SESSION=$session "$hub" remove Game character Crab --confirmed
is '... which the log says' 0 'developer  removal     The character Crab is removed.' "$hub" log Game
is '... beside what it had' 0 'developer  addition    The character Crab is added: It is in the way.' "$hub" log Game
is '... only once' 2 'Game has no character by the name of Crab' "$hub" remove Game character Crab --confirmed
is '... and its source can go' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
sql() { # FILE STATEMENT, by whatever knows SQLite here
    if command -v sqlite3 > /dev/null; then sqlite3 "$1" "$2" || return 1      # Ubuntu's ends with the number of the error
    else python3 -c 'import sqlite3, sys; db = sqlite3.connect(sys.argv[1]); db.execute(sys.argv[2]); db.commit()' "$1" "$2"; fi
}
add='INSERT INTO analytics (occurred_at, event, properties, game, session, tick) VALUES (0,'
is '9: SQL can not add for an agent either' 1 'no event of this kind' sql Game/potslop.sqlite "$add 'addition', '{\"source\":\"agent\",\"kind\":\"art\",\"says\":\"x\"}', 'Game', (SELECT max(id) FROM session), 0)"
is '8: a request is no event' 1 'no event of this kind' sql Game/potslop.sqlite "$add 'request', '{\"source\":\"developer\",\"says\":\"x\"}', 'Game', 1, 0)"
is '7: an agent without a session does nothing' 1 'needs the address of its session' sql Game/potslop.sqlite "$add 'response', '{\"source\":\"agent\",\"says\":\"x\"}', 'Game', 1, 0)"
is '10: an event stays' 1 'an event is not taken out again' sql Game/potslop.sqlite 'DELETE FROM analytics'
is '... as it is' 1 'an event is not changed afterwards' sql Game/potslop.sqlite 'UPDATE analytics SET tick = 1'

# 10: whoever gets around the triggers is found by what git has. An agent tells the developer the name of its commit, and told has it.
around() { # TRIGGER BEFORE STATEMENT [PROJECT]
    sql "${4:-Game}/potslop.sqlite" "DROP TRIGGER $1" && sql "${4:-Game}/potslop.sqlite" "$3" &&
        sql "${4:-Game}/potslop.sqlite" "CREATE TRIGGER $1 BEFORE $2 ON analytics BEGIN SELECT RAISE(ABORT, 'no'); END"
}
fresh; git switch -q -c branch
is '10: a repository that has no develop from elsewhere' 0 'git knows no origin/develop here, so the logs were not held to an earlier version' "$hub" check
git update-ref refs/remotes/origin/develop develop
is '... and one that has' 0 'events that the logs had at ' "$hub" check
HUB_SESSION=$session "$hub" add Game character Crab --confirmed; HUB_SESSION=$session "$hub" respond Game < hub.toml; git commit -q -a -m 'More of them'
told=$(git rev-parse HEAD)
is '... more events are no fault' 0 'are in them as they were' "$hub" check
is '... and what an agent has told can be looked up' 0 'Gone or changed since: none' "$hub" history "$told"
is '... as far as git has it' 2 'git knows no 0123456 here' "$hub" history 0123456
is '... nothing is gone' 0 'Gone or changed since: none' "$hub" history
around event_stays DELETE "DELETE FROM analytics WHERE event = 'addition'"
is '10: one that is taken out' 1 'Gone or changed since: 1' "$hub" history "$told"
is '... is not missed by what never had it' 0 'are in them as they were' "$hub" check
git add -A; git commit -q --amend -m 'Nobody would see it'
is '... not even if git was written anew' 1 'addition    ' "$hub" history "$told"
is '... which git remembers by itself' 1 'addition    ' "$hub" history
git checkout -q "$told" -- Game/potslop.sqlite
is '... until it is back' 0 'Gone or changed since: none' "$hub" history
around event_stays_as_it_is UPDATE "UPDATE analytics SET properties = json_set(properties, '$.says', 'Something else') WHERE event = 'response'"
is '10: one with other words' 1 'response    ' "$hub" history "$told"
git checkout -q "$told" -- Game/potslop.sqlite; sql Game/potslop.sqlite "UPDATE session SET url = 'https://example.org/session/2' WHERE url IS NOT NULL"
is '... or from another session' 1 'Gone or changed since: 2' "$hub" history "$told"
rm Game/potslop.sqlite; "$hub" sync > /dev/null
is '10: a log that was begun anew' 1 'Game: gone or changed since ' "$hub" check
is '... which says how much of it' 1 'events of the log, the first ' "$hub" check
git checkout -q "$told" -- Game/potslop.sqlite; sql Game/potslop.sqlite 'DROP TRIGGER event_stays'
is '10: a log that lets go' 1 'Game: the log does not keep its events: it has no trigger event_stays' "$hub" check
git checkout -q "$told" -- Game/potslop.sqlite
sql Game/potslop.sqlite "$add 'response', '{\"source\":\"agent\",\"says\":\"It was said long ago.\"}', 'Game', (SELECT max(id) FROM session), 0)"; git commit -q -a -m 'As if'
is '10: one that is put in later' 1 'Committed more than a day after the time that they have: 1' "$hub" history

# 10: a project gets another name, and its folder with it, three days later. What the log has stays under the name that it had.
fresh; git switch -q -c branch; git update-ref refs/remotes/origin/develop develop
HUB_SESSION=$session "$hub" add Game character Crab --confirmed; HUB_SESSION=$session "$hub" respond Game < hub.toml
HUB_SESSION=$session "$hub" suggest Game book improves Game/main.c 'It says how.'
git add -A; git commit -q -m 'More of them'; told=$(git rev-parse HEAD)
git mv Game Play; for file in hub.toml Play/project.toml; do swap $file 'Game' 'Play'; done
GIT_COMMITTER_DATE="$(($(date +%s) + 259200)) +0000" git commit -q -a -m 'Another name'
is '10: a log whose folder has another name' 0 'Gone or changed since: none' "$hub" history "$told"
is '... has all that it ever had' 0 'Gone or changed since: none' "$hub" history
is '... and nothing is late for that' 0 'Committed more than a day after the time that they have: none' "$hub" history
is '... and is gone on with' 0 '' env HUB_SESSION=$session "$hub" sync
is '... under the new name' 0 'are in them as they were' "$hub" check
is '... with what was open' 0 'nothing is decided yet: book improves Game/main.c' "$hub" check
is '... which is said again' 0 '' env HUB_SESSION=$session "$hub" suggest Play book improves Play/main.c 'It says how.'
case $("$hub" check) in *'improves Game/main.c'*) report 1 '... in place of what it was' ;; *) report 0 '... in place of what it was' ;; esac
is '... and can be decided' 0 '' "$hub" decide Play book yes
case $("$hub" check) in *'nothing is decided'*) report 1 '... which ends it' ;; *) report 0 '... which ends it' ;; esac
around event_stays DELETE "DELETE FROM analytics WHERE event = 'addition'" Play
is '... but one that is taken out is missed there, too' 1 'Gone or changed since: 1' "$hub" history "$told"

# 11 to 16: what may be used
breaks '11: a licence that is not listed' 'hub.toml does not list the licence ISC of other'           'swap hub.toml "^licence = \"MIT\"" "licence = \"ISC\""'
breaks '11: a licence that is refused'    'the library other is not allowed: LGPL-3.0-only'           'swap hub.toml "^licence = \"MIT\"" "licence = \"LGPL-3.0-only\""'
breaks '11: one of two that are both needed' 'is not allowed: MIT AND LGPL-3.0-only'                  'swap hub.toml "^licence = \"MIT\"" "licence = \"MIT AND LGPL-3.0-only\""'
leaves '11: a licence that is not settled' 'the library other is not settled: BSD-3-Clause'           'swap hub.toml "^licence = \"MIT\"" "licence = \"BSD-3-Clause\""'
leaves '11: an exception changes nothing' 'the library other is not settled: BSD-3-Clause WITH x'     'swap hub.toml "^licence = \"MIT\"" "licence = \"BSD-3-Clause WITH x\""'
breaks '11: a language that is not named' 'Game: has files in Python, which project.toml does not name: Game/a.py' 'echo > Game/a.py'
leaves '12: a platform that is not settled' 'the platform Ubuntu is not settled'                      'swap hub.toml "ubuntu.com\", allowed = true" "ubuntu.com\""'
breaks '13: an asset without a reason'    'drawing does not say why it may be used'                   'swap Game/project.toml "^basis = \"agent\"" ""'
breaks '13: free, by which licence?'      'song is free to use, and does not say under which licence' 'swap Game/project.toml "^licence = \"public domain\"" ""'
breaks '14: music without a year'         'song has no year'                                          'swap Game/project.toml "^year.*" ""'
breaks '14: a work that is too young'     'song is from 1950, and not free by its age before 2046'    'swap Game/project.toml "= 1900" "= 1950"'
fresh; swap Game/project.toml '= 1900' '= 1930\
published = 1931'; "$hub" sync > /dev/null
is '14: music is free by when it was written' 0 'US law counts from publication: it is free from 2027 on' env HUB_TODAY=2026-12-31 "$hub" check
is '... and a year later both agree' 0 'are as POTSLOP/SLOP.MD says' env HUB_TODAY=2027-01-01 "$hub" check
case $(HUB_TODAY=2027-01-01 "$hub" check) in *Open:*) report 1 '... with nothing left open' ;; *) report 0 '... with nothing left open' ;; esac
is '... but a year before it is not' 1 'not free by its age before 2026' env HUB_TODAY=2025-12-31 "$hub" check
leaves '15: a source without an address'  'book has no address'                                       'swap Game/project.toml "^url     = \"https://example.org/book\"" "" && swap Game/project.toml "^archive = \"https://doi.*" ""'
leaves '15: an address that may not last' 'song has no address that lasts'                            'swap Game/project.toml "^archive = \"https://web.*" ""'
fresh; swap Game/project.toml '^archive = "https://doi.*' ''; swap Game/project.toml 'https://example.org/book' 'https://doi.org/10.1000/1'; "$hub" sync > /dev/null
case $("$hub" check) in *'book has no'*) report 1 '... but a DOI lasts by itself' ;; *) report 0 '... but a DOI lasts by itself' ;; esac
breaks '16: a file that is not there'     'Game/song.mid is not there, for song'                      'rm Game/song.mid'
breaks '16: an asset of no source'        'Game/two.png is an asset of no source'                     'echo > Game/two.png'
breaks '16: two files with one name'      'have the same name, and the log keeps one: Game/more/song.mid and Game/song.mid' \
    'mkdir Game/more; cp Game/song.mid Game/more; swap Game/project.toml "\\[\"Game/song.mid\"\\]" "[\"Game/song.mid\", \"Game/more/song.mid\"]"; "$hub" sync > /dev/null'
fresh; swap Game/project.toml '^says    = "It is read."' 'says    = "It is read."\
files   = ["book.pdf"]'; "$hub" sync > /dev/null
is '16: a file that only the log has' 1 'book.pdf, of book, is to be in the log, and is not there: hub put' "$hub" check
echo 'a page' > "$work/book.pdf"
is '... is put there' 0 '' "$hub" put Game book "$work/book.pdf"
is '... and stays' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
mkdir out; is '... and can be taken out' 0 'out/book.pdf' "$hub" take Game book out
is '... as it was' 0 '' cmp out/book.pdf "$work/book.pdf"

# 17: what is about games
game() { # LINE of a source about a game
    printf '[resource.jump]\nkind  = "mechanic"\ntitle = "A jump"\nurl   = "https://doi.org/10.1000/2"\nsays  = "It is high."\n%s\n' "$1" >> Game/project.toml
}
breaks '17: a game from 2005'             'jump is about games, and from 2005. What is not the developer'  'game "year  = 2005"'
breaks '17: one of an unknown year'       'jump is about games, and has no year'                       'game ""'
leaves '17: an older one'                 'are as POTSLOP/SLOP.MD says'                                'game "year  = 2004"'
leaves "17: one of the developer's own"   'are as POTSLOP/SLOP.MD says'                                'game "year  = 2026
basis = \"developer\""'

# 18 to 20: before a merge
fresh; git switch -q -c branch
is '18: nothing has changed' 0 'are as POTSLOP/SLOP.MD says' "$hub" check --merge develop
echo '/* more */' >> Game/main.c; git commit -q -a -m 'More'
is '18: nobody has reviewed it' 1 'Game: nobody has reviewed what has changed since develop' "$hub" check --merge develop
is '... which is to be looked at' 0 'Game: 1 files' "$hub" review develop
echo 'There is a book about it.' > "$work/answer"; input=$work/answer
is '... by an agent' 0 '' env HUB_SESSION=$session "$hub" reviewed develop Game
is '... that responds' 0 '' env HUB_SESSION=$session "$hub" respond Game
input=
git add -A; git commit -q -m 'The log'
is '... and that is enough' 0 'are as POTSLOP/SLOP.MD says' "$hub" check --merge develop
echo '/* and more */' >> Game/main.c; git commit -q -a -m 'And more'
is '... until something changes' 1 'Game: 1 files have changed since the last review' "$hub" check --merge develop
is '20: a suggestion has a source' 2 'Game has no source other' env HUB_SESSION=$session "$hub" suggest Game other improves main.c 'It says how.'
is '... and an effect' 2 'no event of this kind' env HUB_SESSION=$session "$hub" suggest Game book ruins main.c 'It says how.'
is '... and is recorded' 0 '' env HUB_SESSION=$session "$hub" suggest Game book improves main.c 'It says how.'
is '... and open' 0 'nothing is decided yet: book improves main.c' "$hub" check
is '... and is in POTSLOP/TODO.md' 0 '- `Game book`: [A book](https://example.org/book) improves `main.c`. It says how.' cat POTSLOP/TODO.md
is '... with the rest of it' 0 'More' tail -1 POTSLOP/TODO.md
is '... until it is said in other words' 0 '' env HUB_SESSION=$session "$hub" suggest Game book improves main.c 'It says how to do that.'
is '... which take its place' 1 '' grep -q 'It says how\.' POTSLOP/TODO.md
cp POTSLOP/TODO.md "$work/todo"; swap POTSLOP/TODO.md 'It says how' 'It says why'
is '... as the log has it' 1 'POTSLOP/TODO.md does not have what agents have suggested as the logs have it' "$hub" check
is '... which hub sync writes' 0 'POTSLOP/TODO.md: 1 suggestions are open' "$hub" sync
is '... again' 0 '' cmp POTSLOP/TODO.md "$work/todo"
swap POTSLOP/TODO.md '^<!-- Up.*' ''
is '... if there is a place for it' 1 'POTSLOP/TODO.md has no place for what agents have suggested' "$hub" check
cp "$work/todo" POTSLOP/TODO.md
is '... until the developer decides' 0 '' "$hub" decide Game book yes
is '... when it is in POTSLOP/TODO.md no longer' 1 '' grep -q 'Game book' POTSLOP/TODO.md
case $("$hub" check) in *'nothing is decided'*) report 1 '... which ends it' ;; *) report 0 '... which ends it' ;; esac
is '... about something that was suggested' 2 'nobody has suggested song' "$hub" decide Game song no

# 21: what somebody reads is in POTSLOP
breaks '21: a page in another folder'     'Game/NOTES.md is not in POTSLOP'                           'echo > Game/NOTES.md'
breaks '21: records in another folder'    'Game/who.csv is not in POTSLOP'                            'echo > Game/who.csv'
breaks '21: a page at the top'            'NOTES.md is not in POTSLOP'                                'echo > NOTES.md && swap Hub/project.toml "\"README.MD\"" "\"README.MD\", \"NOTES.md\""'
breaks '21: a page that nobody finds'     'README.MD does not lead to POTSLOP/NOTES.md'               'echo > POTSLOP/NOTES.md'
breaks '21: no page with the rules'       'Hub/hub.c names POTSLOP/SLOP.MD, which is not there'       'rm POTSLOP/SLOP.MD'
breaks '21: a page that is gone'          'Game/main.c names HOW-TO.MD, which is not there'           'echo "/* HOW-TO.MD says how. */" >> Game/main.c'
breaks '21: a page without its folder'    'Game/main.c names TODO.md, which is not there'             'echo "/* TODO.md says what. */" >> Game/main.c'
breaks '21: a neighbour that is gone'     'POTSLOP/SLOP.MD names POTSLOP/HOW-TO.MD, which is not there' 'echo "HOW-TO.MD says how." >> POTSLOP/SLOP.MD'
fresh; echo 'TODO.md says what, and README.MD leads here.' >> POTSLOP/SLOP.MD
is '... but a neighbour needs none' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
fresh; echo '/* https://example.org/HOW-TO.MD and how-to.md are none of ours, and POTSLOP/TODO.md is. */' >> Game/main.c
is '... but not what is somewhere else' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
fresh; echo > Game/facts.csv; swap Game/project.toml '^says    = "It is read."' 'says    = "It is read."\
paths   = ["Game/facts.csv"]'; "$hub" sync > /dev/null
is '... but what is from elsewhere stays with its source' 0 'are as POTSLOP/SLOP.MD says' "$hub" check

# 22: the texts that somebody reads
cat > "$work/catalog" <<'EOF'
{
  "sourceLanguage" : "en",
  "strings" : {
    "game.coins" : {
      "comment" : "How many there are.",
      "localizations" : {
        "de" : { "variations" : { "plural" : {
          "one" : { "stringUnit" : { "state" : "translated", "value" : "%lld Münze" } },
          "other" : { "stringUnit" : { "state" : "translated", "value" : "%lld Münzen" } }
        } } },
        "en" : { "variations" : { "plural" : {
          "one" : { "stringUnit" : { "state" : "translated", "value" : "%lld coin" } },
          "other" : { "stringUnit" : { "state" : "translated", "value" : "%lld coins" } }
        } } }
      }
    },
    "game.name" : {
      "comment" : "The name of the game.",
      "localizations" : {
        "en" : { "stringUnit" : { "state" : "translated", "value" : "Walk" } }
      },
      "shouldTranslate" : false
    },
    "game.found.in" : {
      "comment" : "What somebody has found. The second is a place.",
      "localizations" : {
        "de" : { "stringUnit" : { "state" : "translated", "value" : "In „%2$(place)@“: %1$(thing)@" } },
        "en" : { "stringUnit" : { "state" : "translated", "value" : "%1$(thing)@ in “%2$(place)@”" } }
      }
    }
  },
  "version" : "1.0"
}
EOF
cat > "$work/main.c" <<'EOF'
#include <stdio.h>
#include "local.h"
int main(int argc, char **argv)
{
    local_speak(argc > 1 ? argv[1] : NULL);
    printf("%s: ", LOCAL(NAME));
    printf(LOCAL_FOR(1, COINS), 1LL);
    printf(", ");
    printf(LOCAL_FOR(0, COINS), 0LL);
    printf(", ");
    printf(LOCAL(FOUND_IN), "Salt", "Sea");
    puts("");
    return 0;
}
EOF
# A game that has them, and a file for C
worded() {
    fresh
    cp "$work/catalog" Localizable.xcstrings; cp "$work/main.c" "$top/Ada/lovelace/core/local.h" "$top/Ada/lovelace/core/local.c" Game
    swap Hub/project.toml '"README.MD"' '"README.MD", "Localizable.xcstrings"'
    swap Game/project.toml '^\[configuration\]' '[strings]\
first = "game"\
C     = "Game/localizable"\
[configuration]'
    "$hub" sync > /dev/null
}
wrong() { worded; eval "$3" || exit 1; is "$1" 1 "$2" "$hub" check; }
worded
is '22: a game with texts' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -IGame -o "$work/walk" Game/main.c Game/local.c Game/localizable.c || exit 1
is '... in English' 0 'Walk: 1 coin, 0 coins, Salt in “Sea”' "$work/walk" en
is '... in another language' 0 'Walk: 1 Münze, 0 Münzen, In „Sea“: Salt' "$work/walk" de
is '... in that of a country' 0 'Walk: 1 Münze' "$work/walk" de-AT
is '... in the one that is spoken there' 0 'Walk: 1 Münze' env LC_ALL= LC_MESSAGES= LANG=de_CH.UTF-8 "$work/walk"
is '... in one that there is not' 0 'Walk: 1 coin' "$work/walk" fr
is '... and in the one for tests' 0 'Walk: [1 cooiin], [0 cooiins], [Salt iin “Sea”]' "$work/walk" en-XA
wrong '22: a file for C that is behind'     'Game/localizable.c is not what Localizable.xcstrings says: hub sync' 'swap Localizable.xcstrings Münzen Taler'
wrong '22: no catalog at all'               'Game/localizable.h is not what Localizable.xcstrings says'  'rm Localizable.xcstrings'
wrong '22: a key in capitals'               'game.Name is no key'                                        'swap Localizable.xcstrings game.name game.Name'
wrong '22: a text of nobody'                'name.game is a text of no project'                          'swap Localizable.xcstrings game.name name.game'
wrong '22: a text without English'          'game.name has no English text'                              'swap Localizable.xcstrings "\"Walk\"" "\"\""'
wrong '22: a text without a comment'        'game.name has no comment for whoever translates it'         'swap Localizable.xcstrings "The name of the game." ""'
wrong '22: a form that C does not know'     'game.coins has the form few in de'                          'swap Localizable.xcstrings "\"one\"" "\"few\""'
wrong '22: a form that is missing'          'game.coins depends on a number, and has no form for one in de' 'swap Localizable.xcstrings "\"one\"" "\"few\""'
wrong '22: something else to be filled in'  'game.found.in has "@" in de, and "@ @" in English'    'swap Localizable.xcstrings ": %1.(thing)@" ""'
wrong '22: a name in another language'      'game.name is the same in every language, and has a text in fr' 'swap Localizable.xcstrings "\"en\" : { \"stringUnit\" : { \"state\" : \"translated\", \"value\" : \"Walk\" } }" "\"en\" : { \"stringUnit\" : { \"state\" : \"translated\", \"value\" : \"Walk\" } }, \"fr\" : { \"stringUnit\" : { \"state\" : \"translated\", \"value\" : \"Marche\" } }"'
wrong '22: a text that nothing uses'        'nothing in the source has FOUND_IN, which is game.found.in' 'swap Game/main.c "LOCAL(FOUND_IN)" "\"%s %s\""'
worded; swap Localizable.xcstrings '"de" : { "stringUnit".*In „.*' ''; "$hub" sync > /dev/null
is '22: a text that a language lacks is open' 0 'de lacks 1 text: game.found.in' "$hub" check
worded; swap Localizable.xcstrings '"translated", "value" : "In „' '"needs_review", "value" : "In „'
is '... and so is one that somebody has to look at' 0 'de has 1 text that somebody has to look at: game.found.in' "$hub" check
fresh; echo '{' > Localizable.xcstrings
is 'a catalog that is no JSON' 2 'Localizable.xcstrings is no JSON' "$hub" check

# two branches, each with events of its own
fresh
git config merge.hub.driver "'$hub' merge %O %A %B" && git config diff.hub.textconv "'$hub' log"
echo '/*/potslop.sqlite -text diff=hub merge=hub' > .gitattributes; swap Hub/project.toml '"README.MD"' '"README.MD", ".gitattributes"'; "$hub" sync > /dev/null
git add -A; git commit -q -m 'git is told how'
git switch -q -c one; "$hub" add Game character Crab --confirmed; git commit -q -a -m 'One'
git switch -q develop; git switch -q -c two; "$hub" add Game music Tune --confirmed; git commit -q -a -m 'Two'
is 'git shows a log as text' 0 'The music Tune is added.' git show
is 'git merges two logs' 0 '' git merge -q -m 'Both' one
is '... with what one has' 0 'The character Crab is added.' "$hub" log Game
is '... and what the other has' 0 'The music Tune is added.' "$hub" log Game
is '... and that is as it should be' 0 'are as POTSLOP/SLOP.MD says' "$hub" check
is 'all logs in one file' 0 'of 2 projects' "$hub" gather "$work/all.sqlite"

echo "$n tests, $failed failed"
[ $failed = 0 ]

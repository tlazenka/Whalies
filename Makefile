# Gray Whale, and Ms Gray Whale-Clooney.
#
# At the top are the games: "make" with the name of one builds it and starts it. At the bottom are the tests, which run on
# this machine and in Docker. "make" by itself lists both, from the lines with two #. README.MD
# has more about most of the games.

help:
	@sed -n -e 's/^## //p' -e 's/^##$$//p' $(firstword $(MAKEFILE_LIST))

PYTHON ?= python3
MAC    := $(filter Darwin,$(shell uname -s))

# Stops if a program is missing, and says how to get it: $(call needs,cmake,brew install cmake)
needs = @command -v $(1) >/dev/null || { echo "$(@F) needs $(1): $(2)" >&2; exit 1; }

# ======================================================================================================================
##
## THE GAMES, on a Mac. Each of these builds one and starts it. For whaley2010, Xcode does that.
##
##   make gray-whale-c-raylib       Gray Whale in C, in a window
##   make gray-whale-c-text         ... in this terminal
##   make gray-whale-c-web          ... in the browser
##   make gray-whale-objfw-raylib   in Objective-C on ObjFW, in a window by raylib
##   make gray-whale-objfw-sdl      ... in a window by SDL 3
##   make gray-whale-scala-s2d      in Scala, in a window
##   make gray-whale-scala-web      ... in the browser
##   make gray-whale-idris          in C, and Idris keeps the whale alive: LEVEL=3, and TEXT=1 for this terminal
##   make whaley2010                the original of 2010: opens the Xcode project, which has the raylib games as well
##   make whale-clooney             Ms Gray Whale-Clooney, in a window
##   make whale-clooney-web         ... in the browser
##   make snow-nose                 Snow Nose, in this terminal: it is played by typing. See POTSLOP/SNOW-NOSE.md
##   make bubble                    Bubble, a maze with whales, in a window. It is a program in Demandada, our variant of Pascal with its
##                                  assembler: see POTSLOP/DEMANDADA.md
##   make bobble                    ... Bobble, platforms with robots
##   make bubble SPRITES=7          ... with sprites by a small language model, which is in the program: another number or any word gives others.
##                                  The same goes for Bobble. See POTSLOP/SPRITES.md
##   make whaley-ada                Ada Lovelace teaches SQL, on what has happened in Whaley: see POTSLOP/ADA.md. End Session leads from
##                                  her desk to those of the other users
##   make whaley-ada-web            ... in the browser
##   make whaley-ada ARGS="--user Countee"
##                                  ... where Countee Cullen teaches full text search: see POTSLOP/COUNTEE-CULLEN.md
##   make whaley-ada ARGS="--user Whaley"
##                                  ... and where Whaley plays Gray Whale
##   make whaley-ada LOOK=beos      ... with the desks after BeOS: see POTSLOP/LOOKS.md
##   make whaley-ada ARGS=--music   ... beginning with the music, note by note: see POTSLOP/MUSIC.md
##   make whaley-ada ARGS=--script  ... beginning with a script in Demandada that plays Gray Whale: see POTSLOP/ADA.md
##   make whaley-stream             Gray Whale, and next to it the stream of all that happens there. LOOK=beos is for that, too
##   make whaley-ask                asks the event log in this terminal: SQL="SELECT * FROM session". Without SQL it lists the objects of the
##                                  game that is being played, or that was played last
##   make whaley-watch              that game in letters in this terminal, until Ctrl-C
##
##   ARGS="--level 3" hands options to a game. make build/bin/gray-whale-c-raylib only builds it.
##
# ======================================================================================================================

ARGS     ?=
PROGRAMS := gray-whale-c-raylib gray-whale-c-text gray-whale-c-runs gray-whale-objfw-raylib gray-whale-objfw-sdl \
            gray-whale-scala-s2d whale-clooney whaley-ada

.PHONY: help $(PROGRAMS) gray-whale-idris whaley2010 whaley-stream whaley-ask whaley-watch snow-nose bubble bobble demandada sprites train-sprites gray-whale-c-web gray-whale-scala-web \
  whale-clooney-web whaley-ada-web FORCE

LOOK     ?=
with_look = $(if $(LOOK),--look $(LOOK))

$(PROGRAMS): %: build/bin/%
	build/bin/$@ $(if $(filter whaley-ada,$@),$(with_look)) $(ARGS)

# Two programs, and one event log between them
whaley-stream: build/bin/gray-whale-c-raylib build/bin/whaley-ada
	build/bin/gray-whale-c-raylib $(ARGS) & build/bin/whaley-ada --stream --mute $(with_look); wait

# The statement goes to the program as somebody has written it, whatever signs are in it: neither make nor the shell reads it.
ifndef SQL
SQL := SELECT * FROM moment
endif
override SQL := $(value SQL)
export SQL

whaley-ask: build/bin/whaley-ada
	@build/bin/whaley-ada --ask "$$SQL" $(ARGS)

# The picture has 35 lines, or more on a longer phone. A terminal with fewer shows the lower ones.
whaley-watch: build/bin/whaley-ada
	build/bin/whaley-ada --every 0.1 --ask "SELECT line FROM letters WHERE row > (SELECT max(row) FROM letters) + 2 - $$(tput lines)" $(ARGS)

# You play, and Idris steps in. "make -C Idris watch" is the other way round.
gray-whale-idris:
	$(call needs,idris2,brew install idris2)
	$(MAKE) -C Idris play

whaley2010:
	open Whaley.xcodeproj

# It is a game of SlopBlaster, whose Makefile builds it. What it prints is the game, so nothing is said of that.
snow-nose:
	@$(MAKE) --no-print-directory -s -C SlopBlaster build/bin/$@
	@SlopBlaster/build/bin/$@ $(ARGS)

# Programs in Demandada. In Bobble Ctrl jumps, and on a Mac Ctrl with an arrow goes to another space. So the space bar jumps, too.
bubble: build/bin/demandada
	build/bin/demandada $(ARGS) Demandada/games/BUBBLE.PAS $(SPRITES)

bobble: build/bin/demandada
	build/bin/demandada --key space=ctrl $(ARGS) Demandada/games/BOBBLE.PAS $(SPRITES)

# From where "make" has been called, or from a folder with a name of its own
demandada: $(if $(PROGRAM),build/bin/demandada)
	$(if $(PROGRAM),,@echo "make demandada PROGRAM=my.pas runs one of your own."; exit 1)
	build/bin/demandada $(ARGS) "$(PROGRAM)"

# Scripts for the whale. Those that aren't in this folder are some that come along.
.PHONY: try-script watch-script
scripts := $(foreach one,$(or $(SCRIPT),CLIMB.PAS HEIGHTS.PAS),$(or $(firstword $(wildcard $(one) Demandada/scripts/$(one))),$(one)))

build/bin/demandada-whale: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Demandada -B build/demandada-whale -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Memory -DBUILD_TESTING=OFF
	cmake --build build/demandada-whale --parallel --target $(@F)
	$(call into_bin,../demandada-whale/$(@F))

try-script: build/bin/demandada-whale
	build/bin/demandada-whale $(ARGS) $(scripts)

watch-script: shown := $(if $(TEXT),gray-whale-c-text,gray-whale-c-raylib)
watch-script: build/bin/demandada-whale build/bin/$(if $(TEXT),gray-whale-c-text,gray-whale-c-raylib)
	build/bin/demandada-whale --finger build/finger.txt $(ARGS) $(scripts) || test $$? -eq 1
	build/bin/$(shown) --live --script build/finger.txt

# What the program says is the sprites, so nothing is said of building it.
sprites:
	@cmake -S Sprites -B build/sprites -DCMAKE_BUILD_TYPE=Release > /dev/null && cmake --build build/sprites --parallel --target $@ > /dev/null
	@$(if $(WHAT),,echo 'make sprites WHAT="small whale"'; exit 1)
	@build/sprites/sprites $(ARGS) "$(WHAT)" $(NUMBER)

train-sprites:
	@"$(PYTHON)" -c "import numpy" || { echo "pip install numpy" >&2; exit 1; }
	"$(PYTHON)" Sprites/train.py --rom Sprites/sprites.rom

# A page has to come from a server. This one is for this machine only, and goes on until Ctrl-C.
PORT ?= 8000
show  = @echo "http://localhost:$(PORT), until Ctrl-C"; (sleep 1; $(if $(MAC),open,xdg-open) http://localhost:$(PORT)) & \
	"$(PYTHON)" -m http.server --bind 127.0.0.1 --directory $(1) $(PORT)

gray-whale-c-web: gray-whale-c-pages
	$(call show,build/gray-whale-c-pages)

gray-whale-scala-web: whaley-pages
	$(call show,Scala/target/pages)

whale-clooney-web: whale-clooney-pages
	$(call show,build/pages)

whaley-ada-web: whaley-ada-pages
	$(call show,build/whaley-ada-pages)

# ---- Building them ----
#
# A program is named after the language it is in and what shows it, and is in build/bin afterwards. CMake and the others know
# what is out of date, so they are asked each time.

FORCE:

# Links to a program, which is at $(1) as seen from build/bin.
into_bin = @mkdir -p build/bin && ln -sf $(1) $@ && echo "$@"

# Where raylib gets its window from: Desktop is GLFW, which comes with it, SDL is SDL 3, and Memory is for none.
PLATFORM := Desktop

build/bin/gray-whale-c-raylib: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S C -B build/c-raylib -DCMAKE_BUILD_TYPE=Release -DWHALEY_FRONTEND=ON -DPLATFORM=$(PLATFORM) -DBUILD_TESTING=OFF
	cmake --build build/c-raylib --parallel --target $(@F)
	$(call into_bin,../c-raylib/$(@F))

# The first needs no library, and the second looks at the games that both C versions record.
build/bin/gray-whale-c-text build/bin/gray-whale-c-runs: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S C -B build/c-text -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
	cmake --build build/c-text --parallel --target $(@F)
	$(call into_bin,../c-text/$(@F))

build/bin/gray-whale-objfw-raylib: FORCE
	$(call needs,cmake,brew install cmake)
	$(MAKE) -C ObjFW raylib
	$(call into_bin,../../ObjFW/build/raylib/$(@F))

build/bin/gray-whale-objfw-sdl: FORCE
	$(MAKE) -C ObjFW
	$(call into_bin,../../ObjFW/build/$(@F))

build/bin/gray-whale-scala-s2d: FORCE
	@echo "python/whaley.py sbt -- nativeApp/stageNative"
	@"$(PYTHON)" python/whaley.py sbt -- nativeApp/stageNative || { echo "If the compiler didn't find something:" \
		"brew install openjdk@17 python llvm sdl2-compat sdl2_mixer glew pkgconf" >&2; exit 1; }
	$(call into_bin,../../Scala/target/native/$(@F))

# This checks the proofs as well, as that is what compiling is.
build/bin/gray-whale-idris: FORCE
	$(call needs,idris2,brew install idris2)
	$(MAKE) -C Idris
	$(call into_bin,../../Idris/build/exec/$(@F))

build/bin/whale-clooney: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Whale-Clooney/Engine -B build/whale-clooney-raylib -DCMAKE_BUILD_TYPE=Release \
		-DSTADIUM_FRONTEND=ON -DPLATFORM=$(PLATFORM) -DBUILD_TESTING=OFF
	cmake --build build/whale-clooney-raylib --parallel --target $(@F)
	$(call into_bin,../whale-clooney-raylib/$(@F))

build/bin/whaley-ada: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Ada -B build/ada-raylib -DCMAKE_BUILD_TYPE=Release -DPLATFORM=$(PLATFORM) -DBUILD_TESTING=OFF
	cmake --build build/ada-raylib --parallel --target $(@F)
	$(call into_bin,../ada-raylib/$(@F))

build/bin/demandada: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Demandada -B build/demandada-raylib -DCMAKE_BUILD_TYPE=Release -DPLATFORM=$(PLATFORM) -DBUILD_TESTING=OFF
	cmake --build build/demandada-raylib --parallel --target $(@F)
	$(call into_bin,../demandada-raylib/$(@F))

# From its source in Vendor. The desks have the command Timeline if it is there, and take the one that is named here before any other.
build/bin/fossil: FORCE
	@[ -e $@ ] || echo "Vendor/fossil is compiled, which takes a while the first time."
	@$(MAKE) -s -f Ada/fossil.mk --no-print-directory -j$$(getconf _NPROCESSORS_ONLN) TO=build/fossil
	$(call into_bin,../fossil/$(@F))

fossil: build/bin/fossil

FOSSIL ?= $(if $(wildcard build/bin/fossil),$(CURDIR)/build/bin/fossil)
export FOSSIL

# The original of 2010 without a display, on Linux only
build/bin/gray-whale-objc-headless: FORCE
	$(MAKE) -C Objective-C/Harness
	$(call into_bin,../objc-headless/$(@F))

# ======================================================================================================================
##
## WHAT ELSE THERE IS
##
##   make sprites WHAT="small whale"
##                                  what that model writes, as text and in this terminal. It knows dinosaur, whale, robot and bubble. NUMBER=
##                                  chooses one of them
##   make train-sprites             makes the model anew, by what Sprites/shapes.py makes up. It takes NumPy, and half an hour or so
##   make try-script                two scripts in Demandada: one moves the whale, and the other looks on. The first is in
##                                  Demandada/scripts/CLIMB.PAS. See POTSLOP/SCRIPTS.md
##   make try-script SCRIPT=my.pas  one of your own, or one of those there, such as FOURCOIN.PAS. Several can take turns: SCRIPT="a.pas b.pas"
##   make watch-script              the same in a window, or with TEXT=1 in this terminal as the game draws it. SCRIPT= goes here, too
##   make demandada PROGRAM=my.pas  a program of your own in Demandada, in a window. ARGS=--print runs it without one, and ARGS=--cards shows
##                                  what it is translated to
##   make gray-whale-c-runs         looks at the games in ARGS=runs.sqlite, which ARGS="--record runs.sqlite" has kept
##   make gray-whale-c-pages        only builds the page: build/gray-whale-c-pages
##   make whaley-pages              ... of the Scala version: Scala/target/pages
##   make whale-clooney-pages       ... of Ms Gray Whale-Clooney: build/pages
##   make whaley-ada-pages          ... of Ada Lovelace teaches SQL: build/whaley-ada-pages, and the same for GitHub Pages in an archive,
##                                  build/whaley-ada-pages.zip
##   make whaley-pages-publish      tests the page of the Scala version, and puts it on GitHub Pages
##   make web-server                serves the Scala version at http://localhost:9000, from Docker
##   make fossil                    builds Fossil, from Vendor. With it make whaley-ada has a command more: Timeline, in the Builder, opens
##                                  the checkpoints of the interface in a browser. The app for a Mac brings it along.
##   make format                    formats the Swift
##   make format-objc               ... and the Objective-C of the Swift package
##
# ======================================================================================================================

.PHONY: gray-whale-c-pages whaley-pages whale-clooney-pages whaley-ada-pages wasm whaley-pages-publish web-server fossil format format-objc

# "command", as the SDK of Emscripten has a folder called cmake in the path, and GNU Make takes that for the program if it asks no shell.
gray-whale-c-pages:
	$(call needs,emcmake,brew install emscripten)
	emcmake cmake -S C -B build/c-web -DCMAKE_BUILD_TYPE=Release -DWHALEY_FRONTEND=ON -DPLATFORM=Web -DBUILD_TESTING=OFF
	command cmake --build build/c-web --parallel --target gray-whale-c-raylib
	mkdir -p build/$@
	cp build/c-web/gray-whale-c-raylib.html build/$@/index.html
	cp build/c-web/gray-whale-c-raylib.js build/c-web/gray-whale-c-raylib.wasm build/c-web/gray-whale-c-raylib.data \
		build/c-web/A.mp3 build/c-web/B.mp3 build/$@/
	touch build/$@/.nojekyll

whaley-pages:
	"$(PYTHON)" python/whaley.py web package

wasm: whale-clooney-pages

whale-clooney-pages:
	$(call needs,emcmake,brew install emscripten)
	emcmake cmake -S Whale-Clooney/Engine -B build/whale-clooney-web -DCMAKE_BUILD_TYPE=Release \
		-DSTADIUM_FRONTEND=ON -DPLATFORM=Web -DBUILD_TESTING=OFF
	command cmake --build build/whale-clooney-web --parallel --target whale-clooney
	mkdir -p build/pages
	cp build/whale-clooney-web/whale-clooney.html build/pages/index.html
	cp build/whale-clooney-web/whale-clooney.js build/whale-clooney-web/whale-clooney.wasm \
		build/whale-clooney-web/whale-clooney.data build/pages/
	touch build/pages/.nojekyll

# The first time, Emscripten fetches SQLite. A.mp3 and B.mp3 are Gray Whale's music, which the browser streams from beside the page.
whaley-ada-pages:
	$(call needs,emcmake,brew install emscripten)
	emcmake cmake -S Ada -B build/ada-web -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Web -DBUILD_TESTING=OFF
	command cmake --build build/ada-web --parallel --target whaley-ada
	mkdir -p build/$@
	cp build/ada-web/whaley-ada.html build/$@/index.html
	cp build/ada-web/whaley-ada.js build/ada-web/whaley-ada.wasm build/ada-web/whaley-ada.data Assets/A.mp3 Assets/B.mp3 build/$@/
	cp LICENSE-THIRD-PARTY build/$@/LICENSE-THIRD-PARTY.txt
	touch build/$@/.nojekyll
	cd build/$@ && cmake -E tar cf ../$@.zip --format=zip -- \
		index.html whaley-ada.js whaley-ada.wasm whaley-ada.data A.mp3 B.mp3 LICENSE-THIRD-PARTY.txt .nojekyll

whaley-pages-publish: test-pages
	"$(PYTHON)" python/whaley.py web publish

web-server:
	docker compose up --build db server

format:
	swift format . --recursive --in-place

format-objc:
	find Sources -type f \( -name '*.h' -o -name '*.m' \) -exec clang-format -i {} +

# ======================================================================================================================
##
## ADA'S MACHINE. In "Ada teaches Ada" somebody will write a small one, and this is the one that runs it. A translator punches
## cards for a program in Ada, and the machine does what is on them. One of these things is a tap beside the whale: see
## POTSLOP/ADA-TEACHES-ADA.md.
##
##   make try-engine                a program in Ada card by card, four coins, two that are refused, and cards that you type in
##   make try-engine ADA=my.adb     one of your own, card by card, or one of those in Ada/engine/programs, such as operations.adb
##   make try-engine CARDS=my.cards ... in cards
##   make show-cards ADA=my.adb     the cards of a program in Ada, and nothing runs
##   make watch-engine              the four coins in a window, or with TEXT=1 in this terminal. ADA= or CARDS= shows another one
##   make try-closures              a hop that remembers its side and is handed on, two that stay, and a world. And then yours
##
# ======================================================================================================================

.PHONY: try-engine show-cards try-closures watch-engine

engine := build/bin/ada-engine
decks  := Ada/engine/programs

# The program that somebody has asked for. If it isn't in this folder, it is one of those that are there.
wanted := $(or $(ADA),$(CARDS))
found  := $(or $(firstword $(wildcard $(wanted) $(addprefix $(decks)/,$(wanted)))),$(wanted))

# Whether somebody is there to press a key. With SCRIPTED=1 nobody is.
at_keys := $(if $(SCRIPTED),,$(shell test -t 0 && test -t 2 && echo yes))

build/bin/ada-engine: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Ada/engine -B build/ada-engine -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
	cmake --build build/ada-engine --parallel --target $(@F)
	$(call into_bin,../ada-engine/$(@F))

ifneq ($(wanted),)
try-engine: build/bin/ada-engine
	$(engine) $(if $(at_keys),--step,--trace) $(found) || true
else
try-engine: build/bin/ada-engine
	@echo "A program in Ada. On the left are its lines, then the cards that the translator has punched for them, and on the right is the"
	@echo "stack after each card:"
	$(engine) $(if $(at_keys),--step,--trace) $(decks)/climb.adb
	@echo
	@echo "This program brings four coins. Idris has found out how, and has written it:"
	$(engine) $(decks)/four_coins.adb
	@echo
	@echo "The translator checks a program before anything runs. Here a case has forgotten something:"
	! $(engine) $(decks)/forgotten.adb
	@echo
	@echo "The machine looks through the cards as well. These add a number to a truth:"
	! $(engine) $(decks)/muddle.cards
	@echo
ifdef at_keys
	@echo "And now you:"
	$(engine)
else
	@echo "And cards that are typed in, by a script here:"
	printf 'HEIGHT\nLOAD_LITERAL 10\nLESS_THAN_INTEGER\nADD_INTEGER\nNOT\n' | $(engine)
endif
	@echo
	@echo "make watch-engine shows the four coins in a window. There are more programs in $(decks):"
	@echo "make try-engine ADA=operations.adb"
endif

show-cards: ADA ?= climb.adb
show-cards: build/bin/ada-engine
	$(engine) --cards $(or $(found),$(decks)/$(ADA))

# Cards that make a closure which counts. They are shown to whoever is there to type something, and typed in here if nobody is.
counter := LOAD_LITERAL 0;ALLOCATE_REFERENCE;next: SUBPROGRAM [^N] -> N;LOAD_CAPTURED 0;LOAD_INDIRECT_VALUE;INCREMENT;$\
           LOAD_CAPTURED 0;STORE_INDIRECT_VALUE;LOAD_CAPTURED 0;LOAD_INDIRECT_VALUE;RETURN;MAKE_CLOSURE next;$\
           LOAD_VALUE 0;CALL_CLOSURE;LOAD_VALUE 0;CALL_CLOSURE

try-closures: build/bin/ada-engine
	@echo "Milestone 2: closures, as the machines for ML have them. This hop remembers which side is next, and is handed to somebody who"
	@echo "does it until the whale is high enough. Before the colon is who is being done, and in brackets what that has been made with:"
	$(engine) $(if $(at_keys),--step,--trace) $(decks)/hop.cards
	@echo
	@echo "Two hops, each with a side of its own, and the subprogram that has made them is over. In Ada nobody may write that, and in ML"
	@echo "it is nothing special:"
	$(engine) $(if $(at_keys),--step,--trace) $(decks)/two-hops.cards
	@echo
	@echo "And a world. It is a function that says what is somewhere, and whatever comes into it is a new function around the old one. So"
	@echo "the one from before the whale has gone up is still there, on the left:"
	$(engine) $(decks)/a-world.cards
	@echo
ifdef at_keys
	@echo "And now you. These cards make one that counts, and call it twice:"
	@echo
	@echo '$(counter)' | tr ';' '\n' | sed 's/^/    /'
	@echo
	$(engine)
else
	@echo "And one that counts, typed in by a script here:"
	echo '$(counter)' | tr ';' '\n' | $(engine)
endif

# The machine only says what its finger does, and one of the versions of the game does the same. With 1 a program ends that has raised
# something, and there is still something to show. With 2 it has never begun.
watch-engine: shown := $(if $(TEXT),gray-whale-c-text,gray-whale-c-raylib)
watch-engine: build/bin/ada-engine build/bin/$(if $(TEXT),gray-whale-c-text,gray-whale-c-raylib)
	$(engine) --script build/engine.txt $(or $(found),$(decks)/four_coins.adb) || test $$? -eq 1
	build/bin/$(shown) --live --script build/engine.txt

# ======================================================================================================================
##
## COUNTER AND COUNTEE. Countee Cullen teaches full text search, on his poems and those of others: see POTSLOP/COUNTEE-CULLEN.md. His desk is in
## make whaley-ada.
##
##   make try-shelf                 looks for words on the shelf, and shows the poem that a line is from
##   make reading-room              two windows at one table, for two who put a printer's sheet right at the same time
##
# ======================================================================================================================

.PHONY: try-shelf reading-room

build/bin/cullen-shelf: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Cullen -B build/cullen -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
	cmake --build build/cullen --parallel --target $(@F)
	$(call into_bin,../cullen/$(@F))

# The shelf is an SQLite file as well then, and whoever has sqlite3 can ask it, too.
try-shelf: build/bin/cullen-shelf
	build/bin/cullen-shelf --file build/shelf.sqlite $(if $(at_keys),,< Cullen/tests/searches.txt)

# Two programs, and one file of SQLite between them. One piano is enough.
reading-room: build/bin/whaley-ada
	build/bin/whaley-ada --room --size 960 640 $(ARGS) & build/bin/whaley-ada --room --mute --size 960 640 $(ARGS); wait

# ======================================================================================================================
##
## EVERY NOTE IS A ROW. SQL finds things in the music of both desks, and in any other that is a MIDI file: see POTSLOP/MUSIC.md.
##
##   make try-music                 the two pieces as tables, in build/music.sqlite, and what is in both of them
##   make try-music SONGS="a.mid"   ... or these songs. It can be as many as there are.
##   make try-music MELODY="Bb4 G5 F5 Gb5 F5 Eb5 Bb4 G5"
##                                  where that melody is, in whatever key, with one mistake in it at most, or MISTAKES=2
##   make deep-river                Cullen/deep-river.mid again, after a change to its score, Cullen/deep-river.ly
##
# ======================================================================================================================

.PHONY: try-music deep-river

build/bin/ada-music: FORCE
	$(call needs,cmake,brew install cmake)
	cmake -S Ada -B build/ada-raylib -DCMAKE_BUILD_TYPE=Release -DPLATFORM=$(PLATFORM) -DBUILD_TESTING=OFF
	cmake --build build/ada-raylib --parallel --target $(@F)
	$(call into_bin,../ada-raylib/$(@F))

try-music: build/bin/ada-music
	build/bin/ada-music build/music.sqlite $(if $(MELODY),--melody "$(MELODY)") $(if $(MISTAKES),--mistakes $(MISTAKES)) $(SONGS)

deep-river:
	"$(PYTHON)" python/whaley.py score Cullen/deep-river.ly

# ======================================================================================================================
##
## THE HUB. hub.toml lists the projects and what they are made with, every project has a project.toml and a log, and POTSLOP/SLOP.MD has the rules.
##
##   make hub                       the games, and what starts them
##   make hub-check                 whether everything is as POTSLOP/SLOP.MD says, and every event is still in the logs
##   make hub-history               whether every event is still there of all versions of the logs that this copy of the repository has ever had,
##                                  or with SINCE=40b486b of those at that commit
##   make hub-sync                  writes what the toml files say into the logs, and the texts of Localizable.xcstrings for C
##   make hub-log PROJECT=Ada       a log as text
##   make hub-desk                  all logs at Ada's desk, or with PROJECT=Ada only one. It is a copy, so nothing there changes a log
##   make hub-review                what has changed since BASE=origin/develop, for an agent to review before a merge
##   make hub-git                   tells git how to show and merge the logs, for this copy of the repository
##
##   build/bin/hub help             what else there is, such as recording a response
##
# ======================================================================================================================

.PHONY: hub hub-check hub-history hub-sync hub-log hub-desk hub-review hub-git

BASE ?= origin/develop

build/bin/hub: FORCE
	$(call needs,cmake,brew install cmake)
	@mkdir -p build/bin
	@cmake -S Hub -B build/hub -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF > build/hub.log || { cat build/hub.log >&2; exit 1; }
	@cmake --build build/hub --parallel --target $(@F) > build/hub.log || { cat build/hub.log >&2; exit 1; }
	@ln -sf ../hub/$(@F) $@

hub: build/bin/hub
	@build/bin/hub

hub-check hub-sync: hub-%: build/bin/hub
	@build/bin/hub $*

hub-history: build/bin/hub
	@build/bin/hub history $(SINCE)

hub-log: PROJECT ?= Hub
hub-log: build/bin/hub
	@build/bin/hub log $(PROJECT)

hub-review: build/bin/hub
	@build/bin/hub review $(BASE)

hub-desk: build/bin/hub build/bin/whaley-ada
	$(if $(PROJECT),cp $(PROJECT)/potslop.sqlite build/hub-logs.sqlite,build/bin/hub gather build/hub-logs.sqlite)
	build/bin/whaley-ada --log build/hub-logs.sqlite $(ARGS)

# .gitattributes says which files these are for. Without them git takes a log for what it is, a file that it can't show or merge.
hub-git: build/bin/hub
	git config diff.hub.textconv "build/bin/hub log"
	git config merge.hub.name "the events of both logs"
	git config merge.hub.driver "build/bin/hub merge %O %A %B"

# ======================================================================================================================
##
## THE TESTS. "make test" runs them on this machine, and "make test-docker" in Docker, on Linux.
##
##   make test-swift                the general Swift package: Package.swift
##   make test-swift-stadium        the Swift package of Ms Gray Whale-Clooney: Whale-Clooney/Package.swift
##   make test-clooney              ... and her game in C
##   make test-c                    Gray Whale in C, held to 42 recorded games of the original
##   make test-ada                  Ada's Notes, what Whaley puts into her log, Countee Cullen's shelf and lessons, and the music as tables
##   make test-objfw                Gray Whale in Objective-C on ObjFW
##   make test-scala                ... in Scala: on the JVM, on Node and native
##   make test-idris                ... in Idris, with its proofs
##   make test-postgres             what is asked at Countee Cullen's desk, at Postgres as well: whether it says the same. For that it takes
##                                  Postgres 16 or later, on this machine and only as long as it lasts. "make test-ada" has this too, and
##                                  goes without Postgres where there is none.
##   make test-fossil               the checkpoints of the interface, which "make test-ada" reads by Fossil's documents, in Fossil itself: it
##                                  shows them, also as pages, and checks something in that the desk then has
##   make test-engine               Ada's machine. Whether the one in Idris does the same is asked by make test-idris.
##   make test-demandada            Demandada, its translator, and Bubble and Bobble, which are played to their end
##   make test-sprites              the model that writes sprites: whether C and Python write the same by it
##   make test-python               the Python tools, and that raylib and S2D are complete
##   make test-hub                  the hub's tool, and whether everything is as POTSLOP/SLOP.MD says
##   make test-objc                 the original of 2010 itself. This takes Linux, so on a Mac it is for Docker.
##   make test-ios                  ... for iOS, as an unsigned archive. This takes a Mac.
##   make test-apps                 the platform that the raylib games have on an iPhone and on a Mac with Catalyst, and the games on it
##   make test-xcode                builds them as apps, by the Xcode project. This takes a Mac.
##
##   make test-docker-swift         runs one of them in Docker. All but test-ios and test-xcode are there.
##   make test-pages                the page of the Scala version, in Chrome
##   make test-web-server           what "make web-server" serves, while it runs
##
##   With -k, "make test" goes on after a failure.
##
# ======================================================================================================================

EVERYWHERE := python c ada fossil clooney apps objfw swift swift-stadium idris scala
ON_LINUX   := $(EVERYWHERE) objc
ON_A_MAC   := $(EVERYWHERE) ios xcode
ON_LINUX   += engine demandada sprites hub
ON_A_MAC   += engine demandada sprites hub

.PHONY: test test-docker test-postgres $(ON_LINUX:%=test-%) test-ios test-xcode $(ON_LINUX:%=test-docker-%) test-pages test-web-server

test: $(addprefix test-,$(if $(MAC),$(ON_A_MAC),$(ON_LINUX)))
	@echo "All tests have passed."

test-swift:
	$(call needs,swift,xcode-select --install)
	swift test

test-swift-stadium:
	$(call needs,swift,xcode-select --install)
	swift test --package-path Whale-Clooney

test-c:
	$(call needs,cmake,brew install cmake)
	cmake -S C -B build/c -DCMAKE_BUILD_TYPE=RelWithDebInfo
	cmake --build build/c --parallel
	ctest --test-dir build/c --output-on-failure --parallel 4

# Scripts play her in a window that is not there, and build/ada/shots has what they saw.
test-ada:
	$(call needs,cmake,brew install cmake)
	cmake -S Ada -B build/ada -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Memory
	cmake --build build/ada --parallel
	ctest --test-dir build/ada --output-on-failure --parallel 4

test-postgres:
	$(call needs,cmake,brew install cmake)
	cmake -S Ada -B build/ada -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Memory
	cmake --build build/ada --parallel --target cullen_pairs
	"$(PYTHON)" Cullen/tests/postgres.py build/ada/cullen_pairs

test-fossil: build/bin/fossil
	$(call needs,cmake,brew install cmake)
	cmake -S Ada -B build/ada -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Memory
	cmake --build build/ada --parallel --target checkpoint_test
	"$(PYTHON)" Ada/tests/fossil.py build/ada/checkpoint_test build/bin/fossil

test-objfw:
	$(MAKE) -C ObjFW check

test-scala:
	"$(PYTHON)" python/whaley.py sbt -- check coreNative/test

test-idris:
	$(call needs,idris2,brew install idris2)
	$(MAKE) -C Idris check

test-engine:
	$(call needs,cmake,brew install cmake)
	cmake -S Ada/engine -B build/engine -DCMAKE_BUILD_TYPE=Debug
	cmake --build build/engine --parallel
	ctest --test-dir build/engine --output-on-failure --parallel 4

test-demandada:
	$(call needs,cmake,brew install cmake)
	cmake -S Demandada -B build/demandada -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Memory
	cmake --build build/demandada --parallel
	ctest --test-dir build/demandada --output-on-failure --parallel 4

test-sprites:
	$(call needs,cmake,brew install cmake)
	cmake -S Sprites -B build/sprites -DCMAKE_BUILD_TYPE=Release
	cmake --build build/sprites --parallel
	ctest --test-dir build/sprites --output-on-failure

# Plays every scenario on the original: does it still do what is on record?
test-objc:
	$(if $(MAC),@echo "Without a display the original only runs on Linux: make test-docker-objc" >&2; exit 1)
	$(MAKE) -C Objective-C/Harness check

test-ios:
	bash Objective-C/Whaley2010/check-appstore-archive.sh

test-xcode:
	bash Apps/check-apps.sh

# Without UIKit and Metal: a script says what somebody does, and the GPU draws into memory. build/apps/shots has the pictures.
test-apps:
	$(call needs,cmake,brew install cmake)
	cmake -S Apps -B build/apps
	cmake --build build/apps --parallel
	ctest --test-dir build/apps --output-on-failure
	cmake -S Ada -B build/apps-desks -DPLATFORM=UIKit -DBUILD_TESTING=OFF
	cmake --build build/apps-desks --parallel --target whaley-ada
	cmake -S Whale-Clooney/Engine -B build/apps-stadium -DPLATFORM=UIKit -DSTADIUM_FRONTEND=ON -DBUILD_TESTING=OFF
	cmake --build build/apps-stadium --parallel --target whale-clooney
	cmake -S C -B build/apps-whale -DPLATFORM=UIKit -DWHALEY_FRONTEND=ON -DBUILD_TESTING=OFF
	cmake --build build/apps-whale --parallel --target gray-whale-c-raylib
	sh Apps/tests/games.sh build/apps-desks build/apps-stadium build/apps-whale

test-clooney:
	$(call needs,cmake,brew install cmake)
	cmake -S Whale-Clooney/Engine -B build/whale-clooney -DCMAKE_BUILD_TYPE=RelWithDebInfo
	cmake --build build/whale-clooney --parallel
	ctest --test-dir build/whale-clooney --output-on-failure --parallel 4
	"$(PYTHON)" -I Whale-Clooney/Records/Skins/audit_packages.py

test-python:
	"$(PYTHON)" python/whaley.py test

test-hub: build/bin/hub
	cmake -S Hub -B build/hub-test -DCMAKE_BUILD_TYPE=Debug
	cmake --build build/hub-test --parallel
	ctest --test-dir build/hub-test --output-on-failure
	build/bin/hub check

# ---- In Docker ----
#
# Each language has a container with its tools: see Dockerfile.tests. It gets a copy of the repository, and the target does
# there what it does here, so nothing changes on this machine. The first time takes long, as Idris and ObjFW are built from
# source. With DOCKER_DEFAULT_PLATFORM=linux/amd64 a Mac with Apple's processor tests for x86.

container := linux
test-docker-objfw:                           container := linux-objfw
test-docker-idris:                           container := linux-idris
test-docker-scala:                           container := linux-scala
test-docker-swift test-docker-swift-stadium: container := linux-swift

test-docker: $(ON_LINUX:%=test-docker-%)
	@echo "All tests have passed in Docker."

$(ON_LINUX:%=test-docker-%): test-docker-%:
	$(call needs,docker,https://docs.docker.com/desktop/setup/install/mac-install)
	docker compose run --rm --build $(container) make test-$*

# ---- With more around them ----

# Before the first time, in Scala: npm ci && npx playwright install chromium
test-pages: whaley-pages
	cd Scala && npm run test:pages

test-web-server:
	bash scripts/verify-whaley-ssr.sh

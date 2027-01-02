# What is proven about Gray Whale, and what is only tested. Needs Idris 2 and gunzip, and for Ada's machine a C compiler, too.
IDRIS2 ?= idris2
PYTHON ?= python3

# What the versions of the game share
ASSETS     := ../Assets
RECORDINGS := ../Recordings
TRACES     := $(wildcard $(RECORDINGS)/traces/*.trace.gz) lessons.trace.gz

# The program that is made here, and those of the other versions, which the Makefile at the top builds
WHALE    := build/exec/gray-whale-idris
PROGRAMS := ../build/bin

# The original game on Linux, which needs clang and the GCC Objective-C runtime
ORIGINAL := $(PROGRAMS)/gray-whale-objc-headless --resources $(ASSETS) --quiet

# With TEXT=1 the C version plays in the terminal instead of a window. With a window the terminal gets the words: what happens,
# and what Idris does.
SHOWN_BY := $(if $(TEXT),gray-whale-c-text,gray-whale-c-raylib)
WORDS    := $(if $(TEXT),,--words)

# With RECORD=FILE all that is played goes into an SQLite file, and PLAYER=NAME says who you are there: see C/runs.
# The original can't do that, so where it would play the C version does.
RECORDED := $(if $(RECORD),--record $(if $(filter /% ~%,$(RECORD)),$(RECORD),'$(PWD)/$(RECORD)') $(if $(PLAYER),--player '$(PLAYER)'))

# The original as a command for another program to talk to, and the C version
IN_TEXT := $(PROGRAMS)/gray-whale-c-text --resources $(ASSETS) --script - --words $(RECORDED) 2>/dev/null
PIPED   := $(if $(RECORD),$(IN_TEXT),$(ORIGINAL) /dev/stdin /dev/stdout)
PLAYED  := $(if $(RECORD),in-text,original)
GAME    := $(PROGRAMS)/$(SHOWN_BY) --resources $(ASSETS) $(RECORDED)
WINDOW  := $(GAME) --live --script - $(WORDS)
LEVEL   ?= 1

# So many made up games for each level in each of two modes
GAMES ?= 2

# Ada's machine as it is here, and the one in C, which has its list of cards from here
ENGINE := build/exec/ada-engine-idris
IN_C   := ../Ada/engine

# So many made up programs for the two of them, and which ones
MADE_UP ?= 1000
SEED    ?= 1

.PHONY: all check plans machine engine cards gen guide original in-text lessons fingers pilot monkeys people alone watch play window inside clean

# Checks the proofs, as that is what compiling is, and makes the program.
all:
	$(IDRIS2) --build whale.ipkg

# The rest: the levels are those of the game, and the model goes the way of the recordings, frame by frame and by itself.
check: all plans engine guide
	$(PYTHON) tools/levels.py --check
	$(WHALE) check $(TRACES)
	$(WHALE) replay $(TRACES)

# What is planned is partly in Idris, on three pages in POTSLOP. This checks it, and that the Swift on the one is what
# Idris writes, and the cards on the other are in the list for C. That page has programs for Ada's machine.
plans: OUT := Idris/build/plans
plans: machine
	cd .. && $(IDRIS2) --build-dir $(OUT) --check POTSLOP/WHALEY-BUCKS.md
	cd .. && $(IDRIS2) --build-dir $(OUT) --check POTSLOP/COUNTEE-CULLEN.md
	cd .. && IDRIS2_PATH=Idris/build/ttc $(IDRIS2) --build-dir $(OUT) --check POTSLOP/ADA-TEACHES-ADA.md
	cd .. && $(IDRIS2) --build-dir $(OUT) --exec swift POTSLOP/WHALEY-BUCKS.md > $(OUT)/declaration.swift
	cd .. && sed -n '/^@StateMachine/,/^}/p' POTSLOP/WHALEY-BUCKS.md | diff - $(OUT)/declaration.swift
	cd .. && ! grep '^CARD (' POTSLOP/ADA-TEACHES-ADA.md | grep -vxFf Ada/engine/cards.h

# Ada's machine in Idris: src/Engine
machine:
	$(IDRIS2) --build engine.ipkg

# Both of Ada's machines get the same programs: those that come with them, and some that are made up, in cards and in Ada. They have to come
# to the same, card by card, and to refuse the same. So do both translators, with programs in Ada: those of the tests, some that are made up,
# and all of them with mistakes. And what C has from here is still what Idris writes.
engine: all machine build/engine-c
	$(ENGINE) header | diff $(IN_C)/cards.h -
	$(WHALE) cards | diff $(IN_C)/programs/four-coins.cards -
	$(WHALE) ada | diff $(IN_C)/programs/four_coins.adb -
	build/engine-c files $(IN_C)/programs/*.cards $(IN_C)/programs/*.adb > build/programs.txt
	build/engine-c made-up $(SEED) $(MADE_UP) >> build/programs.txt
	build/engine-c ada $(SEED) $(MADE_UP) >> build/programs.txt
	build/engine-c < build/programs.txt > build/engine-c.txt
	$(ENGINE) programs < build/programs.txt > build/engine-idris.txt
	diff build/engine-c.txt build/engine-idris.txt
	@echo "Both machines have done the same with $$(grep -c '^program' build/programs.txt) programs."
	build/engine-c sources $(SEED) $(MADE_UP) $(IN_C)/programs/*.adb > build/sources.txt
	build/engine-c translate < build/sources.txt > build/cards-c.txt
	$(ENGINE) translate < build/sources.txt > build/cards-idris.txt
	diff build/cards-c.txt build/cards-idris.txt
	@echo "Both translators agree about $$(grep -c '^program' build/cards-c.txt) programs in Ada. They refuse $$(grep -c '^refused' build/cards-c.txt), and make the same cards of the others."

# The cards of one program in Ada, as Idris makes them: ADA= is one of Ada/engine/programs, or where another one is, from here.
cards: machine
	@$(ENGINE) translate $(if $(wildcard $(ADA)),$(ADA),$(IN_C)/programs/$(ADA))

build/engine-c: $(addprefix $(IN_C)/,cards.h store.h pc.h processor.h engine.h inside.h engine.c look.c numbers.c reader.c types.c pc.c processor.c \
                  translator.h ada_tree.h translator.c ada_scan.c ada_parse.c ada_check.c ada_punch.c \
                  tests/made_up.h tests/made_up.c tests/made_up_ada.h tests/made_up_ada.c tests/ada_programs.h tests/same.c)
	mkdir -p build
	$(CC) -std=c99 -O1 -I$(IN_C) -o $@ $(filter %.c,$^)

# Writes what C has from here.
gen: all machine
	$(ENGINE) header > $(IN_C)/cards.h
	$(WHALE) cards > $(IN_C)/programs/four-coins.cards
	$(WHALE) ada > $(IN_C)/programs/four_coins.adb
	$(WHALE) steps > $(IN_LOG)/steps.sql
	$(WHALE) scenario > $(IN_LOG)/four-coins.txt

# In Ada's log is a plan for the whale, and the game that has come of it. Both are what Idris writes.
IN_LOG := ../Ada/whaley
guide: all
	$(WHALE) steps | diff $(IN_LOG)/steps.sql -
	$(WHALE) scenario | diff $(IN_LOG)/four-coins.txt -

original:
	$(MAKE) -C .. build/bin/gray-whale-objc-headless

in-text:
	$(MAKE) -C .. build/bin/gray-whale-c-text

# Has the original game play the lessons that the program finds. lessons.trace.gz is the recording of it.
lessons: all original
	$(WHALE) scenario > build/lessons.txt
	$(ORIGINAL) build/lessons.txt build/lessons.trace
	gzip -dc lessons.trace.gz | cmp -s - build/lessons.trace || gzip -9 -n -c build/lessons.trace > lessons.trace.gz
	$(WHALE) replay lessons.trace.gz

# The original plays games in which a finger does whatever comes to its mind, and the model has to do the same. With GAMES=10 this
# takes a quarter of an hour.
fingers: all original
	mkdir -p build/fingers
	for level in 1 2 3 4 5 6; do for mode in 0 1; do for seed in $$(seq $(GAMES)); do \
	  game=build/fingers/level$$level-mode$$mode-$$seed; \
	  $(PYTHON) tools/fingers.py $$level $$mode $$seed 3000 > $$game.txt && \
	  $(ORIGINAL) $$game.txt $$game.trace && gzip -f $$game.trace || exit 1; \
	done; done; done
	$(WHALE) replay build/fingers/*.trace.gz

# Idris plays the original game, all six levels from start to goal.
pilot: all $(PLAYED)
	for level in 1 2 3 4 5 6; do echo "level $$level"; $(WHALE) pilot $$level "$(PIPED)" || exit 1; done

# Players who press, drag and let go at random, 50 of them for a minute each, and 10 who know the way but aren't that exact, alone
# and with Idris. The monkeys take an hour or two, and the people three; with MANY=2 it is less.
monkeys: MANY ?= 50
monkeys: all $(PLAYED)
	for level in 1 2 3 4 5 6; do $(WHALE) monkeys $$level $(MANY) 3600 "$(PIPED)" || exit 1; done

people: MANY ?= 10
people: all $(PLAYED)
	for level in 1 2 3 4 5 6; do $(WHALE) people $$level $(MANY) 20000 "$(PIPED)" || exit 1; done

# In a window, or with TEXT=1 in the terminal. make alone LEVEL=3: you play, by the rules that Idris knows and from the start.
# make watch LEVEL=3: Idris plays. make play LEVEL=3: you play, and Idris sees to it that the whale survives.
alone: window
	mkdir -p build
	$(GAME) --level $(LEVEL) --mode 0 --fresh --save build/alone.sav $(WORDS)

watch: all window
	$(WHALE) pilot $(LEVEL) "$(WINDOW)"

play: all window
	$(WHALE) guard $(LEVEL) "$(WINDOW)"

window:
	$(MAKE) -C .. build/bin/$(SHOWN_BY)

# The C version of the game with its whale moved by Idris, build/exec/gray-whale-idris-inside, held to the recordings of the
# original. Needs CMake.
inside:
	cmake -S inside -B build/inside $(INSIDE)
	cmake --build build/inside --target whaley_inside
	IDRIS2_LIBS=$(CURDIR)/build/inside $(IDRIS2) --build inside.ipkg
	mkdir -p build/traces
	for trace in $(RECORDINGS)/traces/*.trace.gz; do gzip -dc $$trace > build/traces/$$(basename $$trace .gz) || exit 1; done
	build/exec/gray-whale-idris-inside check --pictures $(RECORDINGS)/pictures.txt build/traces/*.trace

clean:
	rm -rf build

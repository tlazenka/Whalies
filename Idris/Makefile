# What is proven about Gray Whale, and what is only tested. IDRIS.MD, at the top of the repository, tells about it, and
# INSTRUCTIONS.MD how to play. Needs Idris 2 and gunzip.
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

.PHONY: all check original in-text lessons fingers pilot monkeys people alone watch play window inside clean

# Checks the proofs, as that is what compiling is, and makes the program.
all:
	$(IDRIS2) --build whale.ipkg

# The rest: the levels are those of the game, and the model goes the way of the recordings, frame by frame and by itself.
check: all
	$(PYTHON) tools/levels.py --check
	$(WHALE) check $(TRACES)
	$(WHALE) replay $(TRACES)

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
# is what IMPLEMENTATION.MD tells about, and takes a quarter of an hour.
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

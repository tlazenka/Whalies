# SlopBlaster: games whose world, saved games and state machines are written down once, in Scala, and whose C, SQL and
# Idris are made from that.
#
# At the top are the games: "make" with the name of one builds it and starts it. Then comes a command for each
# milestone, to try what it brought, then what it takes to change a game, and at the bottom the tests. "make" by itself
# lists all of it, from the lines with two #. POTSLOP/SLOPBLASTER.md tells the rest.

include versions.mk

help:
	@sed -n -e 's/^## //p' -e 's/^##$$//p' $(firstword $(MAKEFILE_LIST))

GAMES := lagoon

# Stops if a program is missing, and says how to get it: $(call needs,scala,brew install scala)
needs = @command -v $(1) >/dev/null || { echo "$(@F) needs $(1): $(2)" >&2; exit 1; }
comma := ,

# ======================================================================================================================
##
## THE GAMES. Each of these builds one and starts it. It takes a C compiler and SQLite, and nothing else. raylib, which
## draws the window, is in the repository as source and is built here: on Linux that takes the headers of X11 as well.
##
##   make lagoon-text               Lagoon, in this terminal
##   make lagoon-window             Lagoon, in a window: with the keys, the mouse, or a finger
##
##   ARGS="mine.sqlite" keeps the game in that file, and goes on with the one that is there.
##   ARGS="mine.sqlite --check" plays the file's log again, and says whether it leads to the file's world.
##   ARGS="mine.sqlite --watch" goes through the game that is in the file, tick by tick and line by line, while it is
##     played or afterwards. From any tick, c plays on in a file of its own: going back and trying again.
##   ARGS="--script games/lagoon/scripts/walk.txt --words" has a script play, or with "--script -" another program.
##   make build/bin/lagoon-text only builds it, and make build/bin/lagoon-window the other.
##
# ======================================================================================================================

ARGS   ?=
CC     ?= cc
CFLAGS ?= -O2

# What a variant of the build is in: one with the sanitizers, one with an SQLite of its own.
BUILD := build$(if $(SANITIZE),/sanitized)$(if $(OLDEST_SQLITE),/oldest-sqlite)$(if $(SQLITE),/own-sqlite)
tools := build/tools

strict   := -std=c99 -Wall -Wextra -Wpedantic $(if $(WERROR),-Werror)
sanitize := $(if $(SANITIZE),-g -fsanitize=address$(comma)undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)

# SQLite is the one that pkg-config knows, or else the system's. SQLITE=DIRECTORY compiles the sqlite3.c that is there
# into the programs instead, and OLDEST_SQLITE=1 fetches the oldest one that will do for that.
ifdef OLDEST_SQLITE
  SQLITE := $(tools)/sqlite-$(SQLITE_OLDEST)
endif
ifdef SQLITE
  sqlite_flags := -I$(SQLITE)
  sqlite_link  := $(BUILD)/sqlite3.o -lm
  sqlite_needs := $(BUILD)/sqlite3.o
else
  sqlite_flags := $(shell pkg-config --cflags sqlite3 2>/dev/null)
  sqlite_link  := $(shell pkg-config --libs sqlite3 2>/dev/null || echo -lsqlite3)
  sqlite_needs :=
endif

runtime := runtime/slop.c

# raylib is in the repository as source, with its licence beside it: in Vendor/raylib, where all games have it from.  It
# is built here, and nothing is written there.  Of its modules the window takes these four so far.  They are built once for all variants of the build.  The compiler is told where the source is from the root of
# the file system, because raylib's renderer includes itself by the name that the compiler has for it.
#
# It is built twice.  For a window: with GLFW, which raylib brings along, and OpenGL 3.3, as raylib's own Makefile
# builds it for a desktop.  And for no display at all: with raylib's own renderer in place of OpenGL, as raylib's own
# CMake builds that.  The tests take the second.
RAYLIB_SOURCE  ?= ../Vendor/raylib/src
raylib_source  := $(abspath $(RAYLIB_SOURCE))
raylib_modules := rcore rshapes rtextures rtext
raylib_shown   := build/raylib-$(RAYLIB_VERSION)-for-a-window
raylib_none    := build/raylib-$(RAYLIB_VERSION)-for-no-display
raylib_window_objects := $(raylib_modules:%=$(raylib_shown)/%.o) $(raylib_shown)/rglfw.o
raylib_objects := $(raylib_modules:%=$(raylib_none)/%.o)

# What a window takes of the system.  On a Mac it is frameworks, which are there, and GLFW is Objective-C: these are
# the ones that raylib's own Makefile names.  Elsewhere it is X11, with its headers and those of four of its
# extensions: on Ubuntu libx11-dev, libxrandr-dev, libxinerama-dev, libxcursor-dev and libxi-dev.  OpenGL is looked for
# when the window opens, and nothing of it is taken to build.  RAYLIB_FLAGS is more for the compiler when it builds
# raylib for a window, such as where those headers are, and RAYLIB_LIBS is what a window is linked with instead.
ifeq ($(shell uname),Darwin)
raylib_for_window := -D_GNU_SOURCE
raylib_for_glfw   := -x objective-c
RAYLIB_LIBS ?= -framework OpenGL -framework Cocoa -framework IOKit -framework CoreAudio -framework CoreVideo -framework QuartzCore
else
raylib_for_window := -D_DEFAULT_SOURCE -D_GLFW_X11
raylib_for_glfw   :=
RAYLIB_LIBS ?= -lX11 -lpthread -ldl -lrt
endif
RAYLIB_FLAGS ?=
raylib_window_flags := -std=c99 -O2 -w -fno-strict-aliasing $(raylib_for_window) -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 \
	-I$(raylib_source) -I$(raylib_source)/external/glfw/include $(RAYLIB_FLAGS)

define raylib_is_the_one
	@mkdir -p $(@D)
	@grep -q '^#define RAYLIB_VERSION  *"$(RAYLIB_VERSION)"' $(raylib_source)/raylib.h \
		|| { echo "$(RAYLIB_SOURCE) is not raylib $(RAYLIB_VERSION), which versions.mk names" >&2; exit 1; }
endef

$(raylib_shown)/rglfw.o: $(raylib_source)/rglfw.c $(raylib_source)/raylib.h
	$(raylib_is_the_one)
	$(CC) $(raylib_for_glfw) -c $< $(raylib_window_flags) -U_GNU_SOURCE -o $@

$(raylib_shown)/%.o: $(raylib_source)/%.c $(raylib_source)/raylib.h
	$(raylib_is_the_one)
	$(CC) -c $< $(raylib_window_flags) -o $@

$(raylib_none)/%.o: $(raylib_source)/%.c $(raylib_source)/raylib.h
	$(raylib_is_the_one)
	$(CC) -std=gnu99 -O2 -w -fno-strict-aliasing -DPLATFORM_MEMORY -DGRAPHICS_API_OPENGL_SOFTWARE -I$(raylib_source) -c $< -o $@

# The scripts of a game in a window: each begins a game in a file of its own, and is held to what it printed last time,
# to the pictures that it took then, one for one, and its file to the log.  The window is twice as large as its
# picture, unless a script says how large it is.  $(1) is the game, $(2) the program, and $(3) where its files go.
define window_scripts
	@rm -rf $(3) && mkdir -p $(3)
	@for script in games/$(1)/windows/*.txt; do \
		test -e $$script || continue; \
		name=$$(basename $$script .txt); made=$(3)/$$name; kept=tests/$(1)-window-$$name; \
		echo "$$script"; mkdir -p $$made; \
		$(2) $$made.sqlite --script $$script --words --player tests --scale 2 --shots $$made --like $$kept > $$made.txt \
			&& diff -u $$kept.txt $$made.txt \
			&& $(BUILD)/bin/$(1)-text $$made.sqlite --check || exit 1; \
		for picture in $$kept/*.png; do \
			test ! -e $$picture || test -e $$made/$$(basename $$picture) \
				|| { echo "$$script takes no picture for $$picture any more" >&2; exit 1; }; \
		done; \
	done
endef

# The programs of a game: the one that plays it in a terminal, the one that plays it in a window, that one again for
# no display, and its tests.
define game
$(BUILD)/bin/$(1)-text: text/text.c $(runtime) runtime/slop.h games/$(1)/gen/$(1).c games/$(1)/gen/$(1).h $(sqlite_needs)
	@mkdir -p $$(@D)
	$$(CC) $$(strict) $$(CFLAGS) $$(sanitize) -D_POSIX_C_SOURCE=200809L -DSLOP_PLAYS=$(1)_game -Iruntime -Igames/$(1)/gen \
		$$(sqlite_flags) text/text.c $(runtime) games/$(1)/gen/$(1).c $$(sqlite_link) -o $$@

$(BUILD)/bin/$(1)-tests: tests/$(1).c $(runtime) runtime/slop.h games/$(1)/gen/$(1).c games/$(1)/gen/$(1).h $(sqlite_needs)
	@mkdir -p $$(@D)
	$$(CC) $$(strict) $$(CFLAGS) $$(sanitize) -Iruntime -Igames/$(1)/gen $$(sqlite_flags) \
		tests/$(1).c $(runtime) games/$(1)/gen/$(1).c $$(sqlite_link) -o $$@

$(BUILD)/bin/$(1)-window: window/window.c $(runtime) runtime/slop.h games/$(1)/gen/$(1).c games/$(1)/gen/$(1).h \
		$(sqlite_needs) $(raylib_window_objects)
	@mkdir -p $$(@D)
	$$(CC) $$(strict) $$(CFLAGS) $$(sanitize) -D_POSIX_C_SOURCE=200809L -DSLOP_PLAYS=$(1)_game -Iruntime \
		-Igames/$(1)/gen -isystem $(raylib_source) $$(sqlite_flags) window/window.c $(runtime) games/$(1)/gen/$(1).c \
		$(raylib_window_objects) $$(sqlite_link) $$(RAYLIB_LIBS) -lm -o $$@

$(BUILD)/bin/$(1)-window-headless: window/window.c $(runtime) runtime/slop.h games/$(1)/gen/$(1).c games/$(1)/gen/$(1).h \
		$(sqlite_needs) $(raylib_objects)
	@mkdir -p $$(@D)
	$$(CC) $$(strict) $$(CFLAGS) $$(sanitize) -D_POSIX_C_SOURCE=200809L -DSLOP_PLAYS=$(1)_game -DSLOP_NO_DISPLAY -Iruntime \
		-Igames/$(1)/gen -isystem $(raylib_source) $$(sqlite_flags) window/window.c $(runtime) games/$(1)/gen/$(1).c \
		$(raylib_objects) $$(sqlite_link) -lm -o $$@

.PHONY: $(1)-text $(1)-window test-$(1) test-$(1)-window test-$(1)-window-shown
$(1)-text: $(BUILD)/bin/$(1)-text
	$(BUILD)/bin/$(1)-text $$(ARGS)

$(1)-window: $(BUILD)/bin/$(1)-window
	$(BUILD)/bin/$(1)-window $$(ARGS)

# What the game is meant to do.  Then each of its scripts, which begins a game in a file of its own and is held to what
# it printed last time, with the file that it leaves, which has to be one whose log leads to its world.  Then each script that watches, which goes through the file
# that the script of the same name has left, and leaves it a file whose log leads to its world.  It is run in the folder
# of those files, so that a file that it puts a game into, to be played on from a tick, is there as well.  Then each
# script that plays on in such a file, which is called what the file is called.  Then what the logs of all the games
# that the scripts have begun come to together, which is held to what it was last time, and has to be refused of no
# files, with something else asked for as well, and of a file that is no game: each as what it is, so that a program
# that stops for another reason is not taken for one that refuses.  Then what the file answers somebody from outside,
# and what it refuses, and a script with a mistake, which has to be refused as well.
test-$(1): $(BUILD)/bin/$(1)-tests $(BUILD)/bin/$(1)-text
	@rm -rf $(BUILD)/tests/$(1) && mkdir -p $(BUILD)/tests/$(1)
	$(BUILD)/bin/$(1)-tests $(BUILD)/tests/$(1)
	@for script in games/$(1)/scripts/*.txt; do \
		name=$$$$(basename $$$$script .txt); file=$(BUILD)/tests/$(1)/$$$$name; echo "$$$$script"; \
		rm -f $$$$file.sqlite $$$$file.sqlite-wal $$$$file.sqlite-shm; \
		$(BUILD)/bin/$(1)-text $$$$file.sqlite --script $$$$script --words --player tests > $$$$file.txt \
			&& diff -u tests/$(1)-$$$$name.txt $$$$file.txt \
			&& $(BUILD)/bin/$(1)-text $$$$file.sqlite --check || exit 1; \
	done
	@for script in games/$(1)/watches/*.txt; do \
		test -e $$$$script || continue; \
		name=$$$$(basename $$$$script .txt); file=$(BUILD)/tests/$(1)/$$$$name; echo "$$$$script"; \
		(cd $(BUILD)/tests/$(1) && ../../bin/$(1)-text $$$$name.sqlite --watch --script - --words --player tests) \
			< $$$$script > $$$$file-watched.txt \
			&& diff -u tests/$(1)-watch-$$$$name.txt $$$$file-watched.txt \
			&& $(BUILD)/bin/$(1)-text $$$$file.sqlite --check || exit 1; \
	done
	@for script in games/$(1)/retries/*.txt; do \
		test -e $$$$script || continue; \
		name=$$$$(basename $$$$script .txt); file=$(BUILD)/tests/$(1)/$$$$name; echo "$$$$script"; \
		test -e $$$$file.sqlite || { echo "no script that watches has put a game into $$$$name.sqlite" >&2; exit 1; }; \
		$(BUILD)/bin/$(1)-text $$$$file.sqlite --script $$$$script --words --player tests > $$$$file.txt \
			&& diff -u tests/$(1)-retry-$$$$name.txt $$$$file.txt \
			&& $(BUILD)/bin/$(1)-text $$$$file.sqlite --check || exit 1; \
	done
	@echo "what the games of games/$(1)/scripts come to together"; \
		$(BUILD)/bin/$(1)-text $$$$(for script in games/$(1)/scripts/*.txt; do echo $(BUILD)/tests/$(1)/$$$$(basename $$$$script .txt).sqlite; done) \
			--tally > $(BUILD)/tests/$(1)/tally-of-scripts.txt \
			&& diff -u tests/$(1)-tally-of-scripts.txt $(BUILD)/tests/$(1)/tally-of-scripts.txt
	@$(BUILD)/bin/$(1)-text --tally 2>/dev/null; test $$$$? -eq 2 \
		|| { echo "$(1)-text has not said how it is asked what files come to, when it was asked of none" >&2; exit 1; }
	@$(BUILD)/bin/$(1)-text --tally --check $(BUILD)/tests/$(1)/walk.sqlite $(BUILD)/tests/$(1)/walk.sqlite 2>/dev/null; test $$$$? -eq 2 \
		|| { echo "$(1)-text has not said how it is asked what files come to, when it was asked for something else as well" >&2; exit 1; }
	@$(BUILD)/bin/$(1)-text $(BUILD)/tests/$(1)/walk.sqlite Makefile --tally 2>&1 | grep -q '^Makefile: ' \
		|| { echo "$(1)-text has not said that a file is no game of $(1), which it was to count with one that is" >&2; exit 1; }
	$(BUILD)/bin/$(1)-text $(BUILD)/tests/$(1)/walk.sqlite --sql "SELECT count(*) FROM event WHERE actor IS NOT NULL"
	@if $(BUILD)/bin/$(1)-text $(BUILD)/tests/$(1)/walk.sqlite --sql "DELETE FROM event" 2>/dev/null; then \
		echo "$(1)-text has let somebody from outside change the log" >&2; exit 1; fi
	@if echo jump | $(BUILD)/bin/$(1)-text 2>/dev/null; then echo "$(1)-text has taken a script that says jump" >&2; exit 1; fi
	@if echo left | $(BUILD)/bin/$(1)-text $(BUILD)/tests/$(1)/walk.sqlite --watch 2>/dev/null; then \
		echo "$(1)-text has let somebody who watches play" >&2; exit 1; fi

# The scripts of the game in a window, with no display.
#
# Then the first script that takes pictures, three times more: with no pictures kept at all, in a window of another
# size, and with its kept pictures but the second of them under the name of the first.  Each has to be refused, and
# for what it is.  And what else has to be refused: playing without a script where there is no display, which the
# escape key would end, lines that the window does not know, among them a picture with a name that leads out of its
# folder and a size for a window that is open already, and a picture with nowhere to go.
#
# Then a script that is longer than what is read of a file at once, from the standard input, with a picture at its
# beginning: raylib looks at the standard input for a key when it has drawn, and must find nothing of the script there.
# What it took would be missing in the middle of a line, which would then be none that the window knows.
test-$(1)-window: $(BUILD)/bin/$(1)-window-headless $(BUILD)/bin/$(1)-text
	$$(call window_scripts,$(1),$(BUILD)/bin/$(1)-window-headless,$(BUILD)/tests/$(1)-window)
	@set -- $$$$(ls tests/$(1)-window-*/*.png 2>/dev/null); test $$$$# -lt 2 || { \
		first=$$$$1; second=$$$$2; kept=$$$$(dirname $$$$first); name=$$$$(basename $$$$kept | sed 's/^$(1)-window-//'); \
		script=games/$(1)/windows/$$$$name.txt; wrong=$(BUILD)/tests/$(1)-window/wrong; said=$$$$wrong/said.txt; \
		play="$(BUILD)/bin/$(1)-window-headless --script $$$$script --shots $$$$wrong/made"; \
		mkdir -p $$$$wrong/made $$$$wrong/none $$$$wrong/other; \
		cp $$$$kept/*.png $$$$wrong/other && cp $$$$second $$$$wrong/other/$$$$(basename $$$$first) || exit 1; \
		if $$$$play --scale 2 --like $$$$wrong/none > /dev/null 2> $$$$said || ! grep -q "there is no picture to hold" $$$$said; then \
			cat $$$$said >&2; echo "$(1)-window-headless has held the pictures of $$$$script to none" >&2; exit 1; fi; \
		if $$$$play --scale 1 --like $$$$kept > /dev/null 2> $$$$said || ! grep -q " pixels, and " $$$$said; then \
			cat $$$$said >&2; echo "$(1)-window-headless has held pictures to others of another size" >&2; exit 1; fi; \
		if $$$$play --scale 2 --like $$$$wrong/other > /dev/null 2> $$$$said \
				|| ! grep -q "$$$$(basename $$$$first) is not like" $$$$said || test $$$$(wc -l < $$$$said) -ne 1; then \
			cat $$$$said >&2; echo "$(1)-window-headless has not said that $$$$first, and it alone, is another picture" >&2; exit 1; fi; }
	@if printf '\033' | $(BUILD)/bin/$(1)-window-headless 2>/dev/null; then \
		echo "$(1)-window-headless has played with no script and no display" >&2; exit 1; fi
	@for line in "jump" "wait 3x" "press 5" "key left 0" "key x" "size 10 10" "shot ../elsewhere" "shot first\nsize 640 480"; do \
		if printf '%b\n' "$$$$line" | $(BUILD)/bin/$(1)-window-headless --script - --shots $(BUILD)/tests/$(1)-window/wrong \
				> /dev/null 2>&1; then \
			echo "$(1)-window-headless has taken a script that says $$$$line" >&2; exit 1; fi; \
	done
	@if echo "shot nowhere" | $(BUILD)/bin/$(1)-window-headless --script - 2>/dev/null; then \
		echo "$(1)-window-headless has taken a picture with nowhere to put it" >&2; exit 1; fi
	@long=$(BUILD)/tests/$(1)-window/long; mkdir -p $$$$long; \
		{ echo "shot first"; awk 'BEGIN { for (i = 0; i < 40000; i++) print "move 1 1" }'; echo look; } > $$$$long.txt; \
		$(BUILD)/bin/$(1)-window-headless --script - --shots $$$$long < $$$$long.txt 2>&1 | grep -q "^tick 0$$$$" \
			|| { echo "$(1)-window-headless has lost some of a long script that came in on the standard input" >&2; exit 1; }

# The same scripts in the window that is built for a display, on the display that there is: OpenGL draws these
# pictures, and they are held to the kept ones, which raylib's own renderer drew.  A machine without a display can
# be given one for it: xvfb-run -a make test-$(1)-window-shown.  It is no part of make test, which takes no display.
# Under the sanitizers the libraries that draw may be found to leak when the window closes, which is not the window's
# doing: ASAN_OPTIONS=detect_leaks=0 leaves that out.
test-$(1)-window-shown: $(BUILD)/bin/$(1)-window $(BUILD)/bin/$(1)-text
	$$(call window_scripts,$(1),$(BUILD)/bin/$(1)-window,$(BUILD)/tests/$(1)-window-shown)
endef
$(foreach g,$(GAMES),$(eval $(call game,$(g))))

ifdef SQLITE
$(BUILD)/sqlite3.o: $(SQLITE)/sqlite3.c
	@mkdir -p $(@D)
	$(CC) -O1 -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -c $< -o $@
endif

# ======================================================================================================================
##
## TRYING A MILESTONE. SlopBlaster is made a milestone at a time, and each of them has a command here that shows what it
## brought. Each begins a game of its own in build/try, and says what it runs, which is how the same is done by hand.
##
##   make try-log                   1  Lagoon in this terminal, kept in a file, and the file's log played again
##   make try-boxes                 2  where something hits and where it can be hurt, and a box changed from outside
##   make try-watch                 3  a game gone through again, tick by tick and line by line
##   make try-crab                  4  an enemy: the crab that is in the way to the first krill
##   make try-again                 5  going back to before a mistake, and playing on from there
##   make try-window                6  Lagoon in a window: with the keys, the mouse, or a finger
##   make try-sizes                 7  boxes as small as in the shooters of Cave, and what they come to in play
##   make try-tally                 8  what a game's log comes to, and how hard the game is because of it
##
##   What is for somebody to play, to watch or to go back in is done by a script where there is no terminal, and for
##   the window where there is no display. SCRIPTED=1 has a script do it everywhere. make try says this list again.
##
# ======================================================================================================================

# A milestone is not done without a command here: its target, its line above, its row in POTSLOP/SLOPBLASTER.md, and its name
# in this list, by which make test tries it and looks for the other three.
tries  := try-log try-boxes try-watch try-crab try-again try-window try-sizes try-tally
try_in := $(BUILD)/try
lagoon_text := $(BUILD)/bin/lagoon-text

.PHONY: try test-try $(tries)

try:
	@sed -n '/^## TRYING/,/^# ====/s/^## \{0,1\}//p' $(firstword $(MAKEFILE_LIST))

# Whether somebody is there: at a terminal, to play and to watch with the keys, and on a display, for the window. What
# the question prints goes to make, so the terminal is looked for where errors go. A Mac has a display.
at_keys    := $(if $(SCRIPTED),,$(shell test -t 0 && test -t 2 && echo yes))
on_display := $(if $(SCRIPTED),,$(if $(filter Darwin,$(shell uname)),yes,$(DISPLAY)))

# Whether Idris 2 is on this machine, for the one try that asks it something. The tests do not: they take a C compiler
# and SQLite, and make test-idris is where Idris is asked.
has_idris := $(if $(SCRIPTED),,$(shell command -v $(or $(IDRIS2),idris2) 2>/dev/null))

# A try begins with no file of its name, and none that was played on from a tick of it: $(call fresh,log)
left_of = $(foreach end,.sqlite .sqlite-wal .sqlite-shm,$(try_in)/$(1)$(end) $(try_in)/$(1)-from-*$(end))
fresh   = mkdir -p $(try_in) && rm -f $(call left_of,$(1))

who_was_what    := SELECT actor.name, member.role FROM member JOIN actor ON actor.id = member.actor \
	ORDER BY actor.name, member.role
where_gone_back := SELECT retry.tick, retry.played, actor.name FROM retry LEFT JOIN actor ON actor.id = retry.actor

try-log: $(lagoon_text)
	@$(call fresh,log)
	@echo "Milestone 1: the world of Lagoon, in a terminal, and its log. The game is kept in $(try_in)/log.sqlite."
ifdef at_keys
	@echo "Somebody plays it, with the keys that the screen names:"
	$(lagoon_text) $(try_in)/log.sqlite
else
	@echo "A script plays it, and walks the calf to its mother:"
	$(lagoon_text) $(try_in)/log.sqlite --script games/lagoon/scripts/walk.txt
endif
	@echo
	@echo "The file has the world as it is now, and a log of all that happened. Played again from the beginning, the"
	@echo "log has to lead to that world:"
	$(lagoon_text) $(try_in)/log.sqlite --check
	@echo
	@echo "The log as sentences, and what there is in it:"
	$(lagoon_text) $(try_in)/log.sqlite --sql "SELECT time, line FROM story"
	$(lagoon_text) $(try_in)/log.sqlite --sql "SELECT kind, count(*) FROM event GROUP BY kind"

# Somebody else changes the file between two stretches of the game, as a second terminal does while one runs: the game
# takes a change up with its next tick either way.
try-boxes: $(lagoon_text)
	@$(call fresh,boxes)
	@echo "Milestone 2: where something hits and where it can be hurt, and the world changed from outside. The game"
	@echo "is kept in $(try_in)/boxes.sqlite. A script swims the calf beside the crab, and shows the boxes:"
	printf 'right 14\nlook\nlook boxes\n' | $(lagoon_text) $(try_in)/boxes.sqlite --script - --words
	@echo
	@echo "The crab snaps in front of the first krill, and a calf bites as far as it is seen to reach. Somebody else,"
	@echo "ada, makes that two cells wider on each side, in SQL:"
	$(lagoon_text) $(try_in)/boxes.sqlite --player ada --sql "UPDATE box SET x = -32, w = 80 WHERE component = 'calf' AND kind = 'hit' AND state = 'swimming'"
	@echo
	@echo "The game takes it up with its next tick, and the krill is eaten past the crab:"
	printf 'wait 1\nlook boxes\n' | $(lagoon_text) $(try_in)/boxes.sqlite --script - --words
	@echo
	@echo "A box that is not generous is refused, whoever asks: here a jellyfish that stings as far as it is seen."
	! $(lagoon_text) $(try_in)/boxes.sqlite --player ada --sql "UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'jelly' AND kind = 'hit'"
	@echo
	@echo "What was changed and by whom is in the log, so the game still plays again from it. And who has been what:"
	$(lagoon_text) $(try_in)/boxes.sqlite --sql "SELECT * FROM change"
	$(lagoon_text) $(try_in)/boxes.sqlite --sql "$(who_was_what)"
	$(lagoon_text) $(try_in)/boxes.sqlite --check
	@echo
	@echo "By hand, while a game runs: make lagoon-text ARGS=$(try_in)/boxes.sqlite goes on with this one. There b"
	@echo "shows the boxes and : takes SQL, and a second terminal can change the file as ada did."

try-watch: $(lagoon_text)
	@$(call fresh,watch)
	@echo "Milestone 3: a game gone through again. A script walks the calf to its mother, in $(try_in)/watch.sqlite:"
	$(lagoon_text) $(try_in)/watch.sqlite --script games/lagoon/scripts/walk.txt
	@echo
ifdef at_keys
	@echo "Somebody goes through that game, with the keys that the screen names. It begins at the end: 0 is the"
	@echo "beginning, and space plays on from where it is."
	$(lagoon_text) $(try_in)/watch.sqlite --watch
else
	@echo "A script goes through that game: to its beginning, on by ticks and back by lines, to what somebody did"
	@echo "next, and to tick 40 with its boxes. It asks the file, and is refused a change: whoever watches only reads."
	$(lagoon_text) $(try_in)/watch.sqlite --watch --script games/lagoon/watches/walk.txt --words
endif
	@echo
	@echo "Whoever watched is in the file as a viewer, beside whoever played:"
	$(lagoon_text) $(try_in)/watch.sqlite --sql "$(who_was_what)"

try-crab: $(lagoon_text)
	@$(call fresh,crab)
	@echo "Milestone 4: an enemy. A crab is in the way to the first krill, which is in the notch behind it, to the"
	@echo "right of where the calf begins. It snaps for five seconds, Y, and rests for five, y. A calf that swims into"
	@echo "it while it snaps is nipped, which costs ten seconds of air. One that gets to it while it rests chases it off."
ifdef at_keys
	@echo "Somebody plays, in $(try_in)/crab.sqlite:"
	$(lagoon_text) $(try_in)/crab.sqlite
else
	@echo "A script swims the calf beside the crab, and into it while it snaps, in $(try_in)/crab.sqlite:"
	$(lagoon_text) $(try_in)/crab.sqlite --script games/lagoon/scripts/crab.txt --words
endif
	@echo
	@echo "What came of it, as the log has it:"
	$(lagoon_text) $(try_in)/crab.sqlite --sql "SELECT time, line FROM story"

try-again: $(lagoon_text)
	@$(call fresh,nipped) && $(call fresh,again)
	@echo "Milestone 5: going back and trying again. A script swims the calf into the crab while it snaps, in"
	@echo "$(try_in)/nipped.sqlite, and it is nipped in tick 15:"
	$(lagoon_text) $(try_in)/nipped.sqlite --script games/lagoon/scripts/crab.txt --words
	@echo
ifdef at_keys
	@echo "Somebody goes back through that game: the left arrow is a tick back, to before the nip. From the tick that"
	@echo "is shown, c plays on in a file of its own, paused at first. The crab rests from tick 100 on."
	$(lagoon_text) $(try_in)/nipped.sqlite --watch
	@for file in $(try_in)/nipped-from-*.sqlite; do test -e "$$file" || continue; echo; \
		echo "$$file says where it was gone back to, of how many ticks, and by whom:"; \
		$(lagoon_text) "$$file" --check && $(lagoon_text) "$$file" --sql "$(where_gone_back)" || exit 1; \
	done
else
	@echo "A program goes back to tick 14, in which the calf got beside the crab, and puts the game as it was then"
	@echo "into a file of its own, which is a saved game like any other:"
	printf 'to 14\ninto $(try_in)/again.sqlite\n' | $(lagoon_text) $(try_in)/nipped.sqlite --watch
	$(lagoon_text) $(try_in)/again.sqlite --check
	@echo
	@echo "A script plays on there. This time the calf waits until the crab rests, and has the krill behind it. Its"
	@echo "last two lines are the file's: where it was gone back to, of how many ticks, and by whom, and what its log"
	@echo "has of the crab."
	$(lagoon_text) $(try_in)/again.sqlite --script games/lagoon/retries/crab-again.txt --words
endif
	@echo
	@echo "The game that was gone back in is as it was, with its nip:"
	$(lagoon_text) $(try_in)/nipped.sqlite --check
	$(lagoon_text) $(try_in)/nipped.sqlite --sql "SELECT tick, kind FROM event WHERE kind IN ('nip', 'chase')"

try-window: $(if $(on_display),$(BUILD)/bin/lagoon-window,$(BUILD)/bin/lagoon-window-headless) $(lagoon_text)
	@$(call fresh,window)
ifdef on_display
	@echo "Milestone 6: Lagoon in a window, kept in $(try_in)/window.sqlite. The mouse, held down, or a finger leads"
	@echo "the calf, and a click or a tap is one cell. The keys are the terminal's: b shows the boxes, p pauses, q leaves."
	$(BUILD)/bin/lagoon-window $(try_in)/window.sqlite
	@echo
	@echo "It is the file that the terminal plays in, and its log has what the mouse did as it has the keys: the"
	@echo "inputs that the arrow keys send."
	$(lagoon_text) $(try_in)/window.sqlite --sql "SELECT kind, count(*) FROM event WHERE actor IS NOT NULL GROUP BY kind"
else
	@echo "Milestone 6: Lagoon in a window, kept in $(try_in)/window.sqlite. There is no display here, so the window"
	@echo "is drawn without one, and a script leads the calf with the mouse: beside the crab, where it waits until the"
	@echo "crab rests, and on to the krill behind it. It takes three pictures. Its last line is what the log has of the"
	@echo "mouse, which is what it has of the keys: the inputs that the arrow keys send, with their first and last tick."
	@rm -rf $(try_in)/window && mkdir -p $(try_in)/window
	$(BUILD)/bin/lagoon-window-headless $(try_in)/window.sqlite --script games/lagoon/windows/lead.txt --words --scale 2 --shots $(try_in)/window
	@echo
	@echo "The pictures are begins.png, beside.png and krill.png in $(try_in)/window. It is the file that the terminal"
	@echo "plays in:"
endif
	$(lagoon_text) $(try_in)/window.sqlite --check

# The file says what its boxes come to, and Idris says what the design comes to, which is where a game begins. Idris
# is asked last, so that all the rest has been shown by then: building its modules can take a while.
try-sizes: $(lagoon_text)
	@$(call fresh,sizes)
	@echo "Milestone 7: boxes as small as in the shooters of Cave, and what they come to when the game runs. The game"
	@echo "is kept in $(try_in)/sizes.sqlite. A calf can be hurt in a quarter of what is seen of it, across and down,"
	@echo "and what is against it hits in half: of 16 parts that is 4, and 8."
	printf 'look boxes\n' | $(lagoon_text) $(try_in)/sizes.sqlite --script - --words
	@echo
	@echo "The file takes no box that is larger, whoever asks: here the one that a calf had before, three quarters."
	! $(lagoon_text) $(try_in)/sizes.sqlite --player ada --sql "UPDATE box SET x = 2, y = 2, w = 12, h = 12 WHERE component = 'calf' AND kind = 'hurt' AND state = 'swimming'"
	@echo
	@echo "What the boxes come to: for every rule about a hit, how near two rows have to be for it to count, and in"
	@echo "which cells of the grid that is."
	$(lagoon_text) $(try_in)/sizes.sqlite --sql "SELECT says FROM meeting"
	@echo
	@echo "A crab that rests is got from the cell on either side of it, and not from above it or from past its"
	@echo "corners: 3 cells. A script has the calf wait beside the crab while it snaps, swim up past its corner a"
	@echo "tick before it rests, and then over it. The crab, y, stays:"
	printf 'right 14\nwait 84\nup\nwait 2\nlook\nright\nlook\n' | $(lagoon_text) $(try_in)/sizes.sqlite --script - --words
	@echo
	@echo "Somebody else, ada, decides that it is to be got from as far above and below as from its sides, and the"
	@echo "file says what that comes to: the cells at its corners as well, which a box that reaches every way takes in."
	$(lagoon_text) $(try_in)/sizes.sqlite --player ada --sql "UPDATE box SET y = -4, h = 24 WHERE component = 'crab' AND kind = 'hurt' AND state = 'resting'"
	$(lagoon_text) $(try_in)/sizes.sqlite --sql "SELECT says FROM meeting WHERE rule = 'chase'"
	@echo
	@echo "And that is what the game does with its next tick: the calf is above the crab, and has got to it now."
	printf 'wait 1\nlook\n' | $(lagoon_text) $(try_in)/sizes.sqlite --script - --words
	$(lagoon_text) $(try_in)/sizes.sqlite --check
	@echo
	@echo "By hand: make lagoon-text ARGS=$(try_in)/sizes.sqlite goes on with this game, where : takes SQL such as"
	@echo "SELECT says FROM meeting. In a window, make lagoon-window ARGS=$(try_in)/sizes.sqlite, b shows the boxes."
	@echo
	@echo "Idris works the same out from the design, which is what a game begins with: for each rule the numbers of"
	@echo "the view, in idris/Lagoon/Meetings.idr. A game as it begins says these:"
	$(lagoon_text) --script games/lagoon/scripts/meetings.txt
ifdef has_idris
	@echo "And Idris, which is built for it first, has to say the same:"
	$(or $(IDRIS2),idris2) --build slop.ipkg
	build/exec/lagoon-meetings
	build/exec/lagoon-meetings | diff -u tests/lagoon-meetings.txt -
else
	@echo "Idris 2 is not $(if $(SCRIPTED),asked by a script,on this machine), so it is not asked here: make test-idris asks it, and holds its lines to these."
endif

# The game says what it goes by, and its file what its log comes to. Somebody else tunes the file between two stretches
# of the game, as a second terminal does while one runs: the game takes that up with its next tick either way.
try-tally: $(lagoon_text)
	@$(call fresh,nips) && $(call fresh,easier)
	@echo "Milestone 8: what a game's log comes to, and how hard the game is because of it. A script swims the calf"
	@echo "into the crab while it snaps, in $(try_in)/nips.sqlite: a nip, which costs 200 ticks of air. The game"
	@echo "looks at its log once a second, and a nip of the last minute makes the next one cost 50 less. tuned says"
	@echo "what the game goes by: what each thing is tuned to, what the game adds to that, and what the two come to."
	printf 'right 16\nwait 5\ntuned\n' | $(lagoon_text) $(try_in)/nips.sqlite --script - --words
	@echo
	@echo "What the log comes to so far is a view of the file, for anybody who asks. So is how hard the game is: what"
	@echo "the log asks for, what the game adds, and what that comes to."
	$(lagoon_text) $(try_in)/nips.sqlite --sql "SELECT name, value, says FROM tally"
	$(lagoon_text) $(try_in)/nips.sqlite --sql "SELECT tunable, wants, adds, comes_to, says FROM difficulty"
	@echo
	@echo "The calf goes away, and swims into the crab again when it snaps again, ten seconds into the game. This nip"
	@echo "costs 150, where 200 would have been all the air that the calf has left. tally is what the log comes to."
	printf 'left 3\nwait 176\nlook\nright 2\nlook\nwait 19\ntally\n' | $(lagoon_text) $(try_in)/nips.sqlite --script - --words
	@echo
	@echo "What the game adds is in the log, as lines of its own: what it adds now, and what it added before. So the"
	@echo "file still plays again from its log."
	$(lagoon_text) $(try_in)/nips.sqlite --sql "SELECT tick, kind, a, b FROM event WHERE kind LIKE 'adjust:%'"
	$(lagoon_text) $(try_in)/nips.sqlite --check
	@echo
	@echo "A program goes through that game again. It asks what the log had come to at the line of the first nip, in"
	@echo "the middle of tick 15, goes back to tick 14, before it, and puts the game as it was then into a file of"
	@echo "its own:"
	printf 'to 14\nnext 2\ntally\nto 14\ninto $(try_in)/easier.sqlite\n' | $(lagoon_text) $(try_in)/nips.sqlite --watch --script -
	@echo
	@echo "A game that was gone back to gives its calf more air, 100 ticks for each time. The script waits until the"
	@echo "game has looked at its log:"
	printf 'wait 7\ntuned\nlook\n' | $(lagoon_text) $(try_in)/easier.sqlite --script - --words
	@echo
	@echo "Somebody else, ada, tunes it: a calf has less air to begin with, and more for each time that the game was"
	@echo "gone back to. What she tunes stays as she tuned it, and the game adds to that."
	$(lagoon_text) $(try_in)/easier.sqlite --player ada --sql "UPDATE tunable SET value = 400 WHERE name = 'breath'"
	$(lagoon_text) $(try_in)/easier.sqlite --player ada --sql "UPDATE tunable SET value = 250 WHERE name = 'ease'"
	printf 'wait 20\ntuned\n' | $(lagoon_text) $(try_in)/easier.sqlite --script - --words
	@echo
	@echo "What the two games come to together: for each thing that is counted, in how many games, the sum, the least"
	@echo "and the most. The second game has the first fourteen ticks of the first, and counts them as its own."
	$(lagoon_text) $(try_in)/nips.sqlite $(try_in)/easier.sqlite --tally
	$(lagoon_text) $(try_in)/easier.sqlite --check
	@echo
	@echo "By hand: make lagoon-text ARGS=$(try_in)/easier.sqlite goes on with this game. There t shows what the log"
	@echo "comes to and what the game goes by, and v goes back through the game, where t shows both as they were."

# Every milestone can still be tried: each of the commands above, with a script in place of somebody at the keys. And
# each has its line in the list that make try says and its row in the table of POTSLOP/SLOPBLASTER.md, which begins with the
# number of the milestone and has the command in its third column. Neither names a command that is not there, and nor
# does the rest of the document.
test-try: $(lagoon_text) $(BUILD)/bin/lagoon-window-headless
	@mkdir -p $(BUILD)/tests
	@listed=$$($(MAKE) --no-print-directory try | sed -n 's/^  make \(try-[a-z-]*\) .*/\1/p'); \
		rows=$$(sed -n 's/^| [0-9][0-9]* | [^|]* | .make \(try-[a-z-]*\). | .*/\1/p' ../POTSLOP/SLOPBLASTER.md); \
		written=$$(grep -o 'make try-[a-z-]*' ../POTSLOP/SLOPBLASTER.md | sed 's/^make //' | sort -u); \
		for name in $(tries); do \
			echo "$$listed" | grep -qx "$$name" || { echo "make try does not name $$name" >&2; exit 1; }; \
			echo "$$rows" | grep -qx "$$name" || { echo "POTSLOP/SLOPBLASTER.md has no row for make $$name in its table of milestones" >&2; exit 1; }; \
		done; \
		for name in $$listed $$written; do \
			case " $(tries) " in *" $$name "*) ;; *) echo "make $$name is named, and is not there to try" >&2; exit 1;; esac; \
		done
	@$(MAKE) --no-print-directory SCRIPTED=1 $(tries) > $(BUILD)/tests/try.txt 2>&1 \
		|| { cat $(BUILD)/tests/try.txt >&2; echo "a milestone cannot be tried any more: the last lines say which" >&2; exit 1; }
	@echo "Every milestone can be tried: $(tries)."

# ======================================================================================================================
##
## CHANGING A GAME. Its world and its machines are in games/NAME/NAME.scala. Its C and SQL in games/NAME/gen are written
## from that, and so is what Idris holds its boxes to, in idris/. This takes Java 25 and Scala 3.10 (../Brewfile).
##
##   make gen                       writes games/*/gen and idris/*/Boxes.idr again
##   make doctor                    says what this machine has, and what SlopBlaster is written against
##
##   FETCH_SCALA=1 takes Scala as its makers pack it, into build/tools, where there is no Homebrew.
##
# ======================================================================================================================

.PHONY: help gen doctor test test-gen test-schema test-idris clean

SCALA  ?= scala
IDRIS2 ?= idris2
scala_sources := $(sort $(wildcard schema/*.scala schema/slop/*.scala games/*.scala games/*/*.scala))

scala_platform := $(shell uname -m | sed -e s/arm64/aarch64/)-$(if $(filter Darwin,$(shell uname -s)),apple-darwin,pc-linux)
scala_packed   := scala3-$(SCALA_VERSION)-$(scala_platform)
ifdef FETCH_SCALA
  SCALA       := $(tools)/$(scala_packed)/bin/scala
  scala_needs := $(tools)/$(scala_packed)/bin/scala
endif

# Homebrew keeps its Java 25 out of the way, so it is pointed to here, unless JAVA_HOME says where another one is.
ifndef JAVA_HOME
  brewed_java := $(firstword $(wildcard /opt/homebrew/opt/openjdk@$(JDK_VERSION)/libexec /usr/local/opt/openjdk@$(JDK_VERSION)/libexec \
                   /home/linuxbrew/.linuxbrew/opt/openjdk@$(JDK_VERSION)/libexec))
  ifneq ($(brewed_java),)
    export JAVA_HOME := $(firstword $(wildcard $(brewed_java)/openjdk.jdk/Contents/Home) $(brewed_java))
  endif
endif

# No compilation server, which would be fetched from the network: the compiler that came with Scala does it.
gen: $(scala_needs)
	$(call needs,$(SCALA),brew install scala)
	$(SCALA) run --server=false $(scala_sources) --main-class games.Games -- write .

# The checksum is the first 64 characters of the file beside the archive, whatever else that file says, and the archive
# is unpacked without its own top folder, whatever that is called.
$(tools)/$(scala_packed)/bin/scala:
	@rm -rf $(tools)/$(scala_packed) && mkdir -p $(tools)/$(scala_packed)
	cd $(tools) && curl -fsSLO $(SCALA_RELEASES)/$(SCALA_VERSION)/$(scala_packed).tar.gz \
		&& curl -fsSLO $(SCALA_RELEASES)/$(SCALA_VERSION)/$(scala_packed).tar.gz.sha256
	@cd $(tools) && published="$$(cut -c1-64 $(scala_packed).tar.gz.sha256)" \
		&& fetched="$$( (sha256sum $(scala_packed).tar.gz 2>/dev/null || shasum -a 256 $(scala_packed).tar.gz) | cut -c1-64)" \
		&& if test -z "$$fetched" || test "$$published" != "$$fetched"; then \
			echo "$(scala_packed).tar.gz does not have the checksum that is published beside it" >&2; exit 1; fi
	cd $(tools) && tar -xzf $(scala_packed).tar.gz -C $(scala_packed) --strip-components=1 \
		&& rm $(scala_packed).tar.gz $(scala_packed).tar.gz.sha256
	@test -x $@ || { echo "$(scala_packed).tar.gz has no bin/scala in it" >&2; exit 1; }

$(tools)/sqlite-$(SQLITE_OLDEST)/sqlite3.c:
	@mkdir -p $(@D)
	curl -fsSL -o $(tools)/sqlite-$(SQLITE_OLDEST).zip $(SQLITE_OLDEST_ZIP)
	@sha256sum $(tools)/sqlite-$(SQLITE_OLDEST).zip 2>/dev/null || shasum -a 256 $(tools)/sqlite-$(SQLITE_OLDEST).zip
	unzip -q -o -j $(tools)/sqlite-$(SQLITE_OLDEST).zip -d $(@D)
	@touch $@

$(BUILD)/bin/sqlite-version: $(sqlite_needs)
	@mkdir -p $(@D)
	@printf '#include <sqlite3.h>\n#include <stdio.h>\nint main(void) { puts(sqlite3_libversion()); return 0; }\n' \
		| $(CC) -x c - -x none $(sqlite_flags) $(sqlite_link) -o $@

doctor: $(BUILD)/bin/sqlite-version $(scala_needs)
	@echo "This machine has, and SlopBlaster is written against:"
	@printf '  %-11s %-44s %s\n' "C compiler" "$$($(CC) --version 2>/dev/null | head -1)" "C99"
	@printf '  %-11s %-44s %s\n' "SQLite" "$$($(BUILD)/bin/sqlite-version)" "$(SQLITE_OLDEST) or later"
	@printf '  %-11s %-44s %s\n' "Java" "$$( ($${JAVA_HOME:+$$JAVA_HOME/bin/}java -version 2>&1 || echo none) | grep -v '^Picked up' | head -1)" "$(JDK_VERSION)"
	@printf '  %-11s %-44s %s\n' "Scala" "$$( ($(SCALA) --version 2>/dev/null || echo none) | tail -1)" "$(SCALA_VERSION)"
	@printf '  %-11s %-44s %s\n' "Idris 2" "$$( ($(IDRIS2) --version 2>/dev/null || echo none) | head -1)" "$(IDRIS_VERSION)"
	@printf '  %-11s %-44s %s\n' "raylib" "$$( (sed -n 's/^.define RAYLIB_VERSION  *"\(.*\)"/\1, as source in the repository/p' $(raylib_source)/raylib.h 2>/dev/null | grep . || echo none) | head -1)" "$(RAYLIB_VERSION)"
	@echo "A game is played with the first two, in a terminal and in a window: raylib, which draws the window, is built"
	@echo "from its source in the repository. Java and Scala are for changing a game (make gen), and Idris for checking"
	@echo "that its boxes are generous, and for saying what they come to when the game runs (make test-idris)."

clean:
	rm -rf build

# ======================================================================================================================
##
## THE TESTS
##
##   make test                      every game: what it is meant to do, its scripts in the terminal: played, watched,
##                                  and played on from a tick; and its scripts in a window, with their pictures. Then
##                                  every milestone is tried, by script
##   make test-lagoon-window-shown  the scripts of the window again, in a window on the display that there is
##   make test-gen                  does the schema still write what is in games/*/gen and idris/? Takes Java and Scala.
##   make test-schema               does its check refuse a design with a mistake in it? The same.
##   make test-idris                are the boxes of every game generous, and its rules about hits fair? And does Idris
##                                  say of a design what the file says of the game: what the boxes come to? Takes Idris 2.
##
##   SANITIZE=1 builds with the address and undefined-behaviour sanitizers, WERROR=1 takes no warnings, and
##   OLDEST_SQLITE=1 fetches the oldest SQLite that will do (versions.mk) and tests on that.
##
# ======================================================================================================================

test: $(GAMES:%=test-%) $(GAMES:%=test-%-window) test-try
	@echo "All tests have passed."

test-gen: gen
	git diff --exit-code -- games idris
	@test -z "$$(git status --porcelain -- games idris)" || { git status --short -- games idris; \
		echo "make gen has written files that the repository does not have" >&2; exit 1; }
	@echo "games/*/gen and idris/ are what the schema writes."

# Mistakes that the check of a design has to find, each made in a copy of Lagoon. "make gen" does not compile them.
test-schema: $(scala_needs)
	$(call needs,$(SCALA),brew install scala)
	$(SCALA) run --server=false $(scala_sources) schema/tests/Mistakes.scala --main-class slop.tests.Mistakes

# Idris takes the modules that slop.ipkg names, so every one that is in idris/ has to be named there.  It checks them
# all, which is where a box that is not generous and a rule about a hit that there cannot be are refused.  Then it
# builds the one that says what the boxes of Lagoon come to when the game runs, and that is run: its lines have to be
# the ones that the file of a game says of its boxes as the game begins, which the tests of the game keep.
test-idris:
	$(call needs,$(IDRIS2),brew install idris2)
	@for file in $$(find idris -name '*.idr' | sort); do \
		module=$$(echo "$$file" | sed -e 's|^idris/||' -e 's|\.idr$$||' -e 's|/|.|g'); \
		tr -s ' ,=' '\n\n\n' < slop.ipkg | grep -qxF "$$module" \
			|| { echo "slop.ipkg does not name the module $$module, so Idris would not look at $$file" >&2; exit 1; }; \
	done
	$(IDRIS2) --typecheck slop.ipkg
	@echo "Idris has taken every module in idris/: the boxes are generous, and the rules about hits are fair."
	$(IDRIS2) --build slop.ipkg
	@mkdir -p $(BUILD)/tests
	build/exec/lagoon-meetings > $(BUILD)/tests/lagoon-meetings-by-idris.txt
	diff -u tests/lagoon-meetings.txt $(BUILD)/tests/lagoon-meetings-by-idris.txt
	@echo "And Idris says of Lagoon's design what the file of a game says of its boxes: how near two rows have to be for"
	@echo "a hit to count, and in how many cells of the grid that is."

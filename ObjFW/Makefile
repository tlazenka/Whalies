# Gray Whale in Objective-C on ObjFW, with SDL 3 or raylib for the window and the sound: INSTRUCTIONS.MD says what it needs.
#
#     make                   builds it with SDL: build/gray-whale-objfw-sdl
#     make raylib            builds it with raylib: build/raylib/gray-whale-objfw-raylib
#     make -j4 check         plays the recordings of the original on it: is everything the same?
#     make check-raylib      does raylib paint the same pictures here as for the C version?
#
# This needs clang and ObjFW 1.5 (https://objfw.nil.im), whose objfw-config has to be on the PATH or be given as
# OBJFW_CONFIG=. For SDL it needs SDL 3.4 and SDL_mixer 3.2, from Homebrew or known to pkg-config. raylib is in this repository,
# and needs CMake. The first check needs neither.

OBJFW_CONFIG ?= objfw-config
PKG_CONFIG   ?= pkg-config
CC           := clang
BUILD        ?= build
PLATFORM     := Desktop

# What the versions of the game share, and the C version for its pictures
ASSETS       := ../Assets
RECORDINGS   := ../Recordings
C_VERSION    := ../C

# No contraction, no fast-math: the numbers of the original are part of the game.
FLAGS   := -std=gnu11 -O2 -g -ffp-contract=off -Wall -Wextra -Wno-unused-parameter -Icocos2d -IGame -ISupport -IDesktop -ISDL
CFLAGS  ?=

# make ASSERTIONS=1 stops the game where cocos2d finds that something is wrong. A release build of the original doesn't,
# and two recordings need that: on the small screen the menu has no background picture.
ifndef ASSERTIONS
FLAGS   += -DNDEBUG
endif

# "raylib" says so itself: see raylib/CMakeLists.txt.
ifneq ($(filter-out raylib clean,$(or $(MAKECMDGOALS),all)),)
ifeq ($(shell command -v $(OBJFW_CONFIG) 2>/dev/null),)
$(error This needs ObjFW 1.5, and there is no $(OBJFW_CONFIG), which comes with it. "brew install objfw" installs it on \
macOS, and on Linux with Homebrew; https://objfw.nil.im has its source. OBJFW_CONFIG= says where it is if it isn't on the PATH)
endif
endif

# Where SDL 3 and SDL_mixer 3 are. Only what has a window by SDL asks for them.
ifneq ($(filter all $(BUILD)/gray-whale-objfw-sdl $(BUILD)/film,$(or $(MAKECMDGOALS),all)),)
SDL := sdl3 sdl3-mixer
ifeq ($(shell $(PKG_CONFIG) --exists $(SDL) 2>/dev/null && echo found),found)
SDL_FLAGS := $(shell $(PKG_CONFIG) --cflags $(SDL))
SDL_LIBS  := $(shell $(PKG_CONFIG) --libs $(SDL))
else
# pkg-config gives up on SDL_mixer if it can't find all that SDL_mixer was built with, down to the last library, and Homebrew
# keeps some of those to itself. This needs none of them, and the folder into which Homebrew links everything has the rest.
HOMEBREW := $(shell brew --prefix 2>/dev/null)
ifneq ($(and $(wildcard $(HOMEBREW)/include/SDL3/SDL.h),$(wildcard $(HOMEBREW)/include/SDL3_mixer/SDL_mixer.h)),)
SDL_FLAGS := -I$(HOMEBREW)/include
SDL_LIBS  := -L$(HOMEBREW)/lib -lSDL3_mixer -lSDL3
else
$(shell $(PKG_CONFIG) --print-errors --exists $(SDL) >&2)
$(error This needs SDL 3 and SDL_mixer 3. "brew install sdl3 sdl3_mixer" installs them. If they are in a place of their own, \
PKG_CONFIG_PATH= tells pkg-config where)
endif
endif
endif

OBJFW   := $(shell $(OBJFW_CONFIG) --cppflags --objcflags 2>/dev/null)
LIBS    := $(shell $(OBJFW_CONFIG) --ldflags --libs --rpath 2>/dev/null) -lm

COMMON  := $(patsubst %.m,$(BUILD)/%.o,$(wildcard cocos2d/*.m cocos2d/Support/*.m Support/*.m Game/*.m)) \
           $(BUILD)/cocos2d/Support/ccMath.o
GAME    := $(patsubst %.m,$(BUILD)/%.o,$(wildcard Desktop/*.m SDL/*.m))
REPLAY  := $(addprefix $(BUILD)/tests/,Replay.o Recording.o Everything.o State.o SimpleAudioEngine.o)
FILM    := $(addprefix $(BUILD)/tests/,Film.o FilmSDL.o Recording.o SimpleAudioEngine.o) $(BUILD)/SDL/CCSDLPainter.o

GAMES   := $(basename $(basename $(notdir $(wildcard $(RECORDINGS)/traces/*.trace.gz))))

all: $(BUILD)/gray-whale-objfw-sdl

$(BUILD)/gray-whale-objfw-sdl: $(COMMON) $(GAME)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS) $(SDL_LIBS)

$(BUILD)/replay: $(COMMON) $(REPLAY)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

$(BUILD)/film: $(COMMON) $(FILM)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS) $(SDL_LIBS)

$(GAME) $(BUILD)/tests/FilmSDL.o: FLAGS += $(SDL_FLAGS)

$(BUILD)/%.o: %.m
	@mkdir -p $(dir $@)
	$(CC) $(FLAGS) $(OBJFW) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

check: $(GAMES:%=check-%)
	@echo "every recording of the original is the same here"

check-%: $(BUILD)/replay
	@$(BUILD)/replay --pictures=$(RECORDINGS)/pictures.txt $(RECORDINGS)/traces/$*.trace.gz

# raylib is the one that the Stadium vendors, with its CMake: see raylib/CMakeLists.txt.
raylib:
	cmake -S raylib -B $(BUILD)/raylib -DPLATFORM=$(PLATFORM) -DOBJFW_CONFIG="$(OBJFW_CONFIG)"
	cmake --build $(BUILD)/raylib --parallel

# The C version and this one play the same recording, each paints every 30th frame with raylib's software renderer, and
# no pixel may differ. Between them these three have every kind of thing that is painted; PICTURES= takes others.
PICTURES := first-game menu-title-dust menu-scene-changes

check-raylib: $(PICTURES:%=pictures-%)
	@echo "raylib paints the same here as for the C version"

pictures-%: painters
	@mkdir -p $(BUILD)/pictures/$*
	@gunzip -c $(RECORDINGS)/traces/$*.trace.gz > $(BUILD)/pictures/$*.trace
	@$(BUILD)/c/gray-whale-c-raylib --resources $(ASSETS) --look 2010 --trace $(BUILD)/pictures/$*.trace \
		--shots $(BUILD)/pictures/$* --shot-every 30 > $(BUILD)/pictures/$*.log
	@$(BUILD)/memory/film-raylib --every=30 --like=$(BUILD)/pictures/$* $(RECORDINGS)/traces/$*.trace.gz

painters:
	cmake -S $(C_VERSION) -B $(BUILD)/c -DCMAKE_BUILD_TYPE=Release -DWHALEY_FRONTEND=ON -DPLATFORM=Memory -DBUILD_TESTING=OFF
	cmake --build $(BUILD)/c --parallel --target gray-whale-c-raylib
	cmake -S raylib -B $(BUILD)/memory -DPLATFORM=Memory -DOBJFW_CONFIG="$(OBJFW_CONFIG)"
	cmake --build $(BUILD)/memory --parallel

clean:
	rm -rf $(BUILD)

.PHONY: all check raylib check-raylib painters clean
.SECONDARY:
-include $(patsubst %.o,%.d,$(COMMON) $(GAME) $(REPLAY) $(FILM))

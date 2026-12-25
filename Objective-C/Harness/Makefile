# The original game without a device: builds the Objective-C game (../Whaley2010)
# and its cocos2d-iphone 2.2 (../WhaleyCocos2D) on Linux, headless, to record
# ground-truth traces.  Needs only clang and the GCC Objective-C runtime:
#
#     apt install clang libobjc-13-dev zlib1g-dev
#
#     make              builds it: build/objc-headless/gray-whale-objc-headless
#                       at the top of the repository
#     make -j4 check    plays every scenario on it; does it do what the traces
#                       in Recordings say?
#     make -j4 record   the same, and what it does becomes these traces
#
# RECORDINGS= names another folder with scenarios and traces.  IMPLEMENTATION.MD, at
# the top of the repository, says how to read them.

ROOT       ?= ../..
BUILD      ?= $(ROOT)/build/objc-headless
APP        ?= ../Whaley2010
LIBS       ?= ../WhaleyCocos2D/Sources/Cocos2D
RESOURCES  ?= $(ROOT)/Assets
RECORDINGS ?= $(ROOT)/Recordings
PROGRAM    := $(BUILD)/gray-whale-objc-headless
ORIG       := $(APP)/Game
BOOTSTRAP  := $(APP)/Bootstrap
COCOS      := $(LIBS)/cocos2d
KAZMATH    := $(LIBS)/kazmath

CC        := clang
GCC_INC   := $(shell gcc -print-file-name=include)
GCC_LIB   := $(dir $(shell gcc -print-file-name=libobjc.so))

# Release configuration of the Xcode project: NDEBUG and NS_BLOCK_ASSERTIONS,
# COCOS2D_DEBUG unset.  CONFIG=debug turns the assertions back on (used to
# check that the harness itself trips none of them).
CONFIG    ?= release
ifeq ($(CONFIG),release)
CFG_DEFS  := -DNDEBUG -DNS_BLOCK_ASSERTIONS=1
else
CFG_DEFS  := -DDEBUG=1 -DCOCOS2D_DEBUG=1
endif

# The traces have the names that levels 2, 3 and 5 had before their paintings
# were replaced.  TITLES= builds the game with the names it shows now.
TITLES    ?= -DWHALEY_TITLES_2010

# IEEE arithmetic exactly as written: no contraction, no fast-math.
COMMON    := -g -O1 -ffp-contract=off -fno-fast-math -fno-builtin -fno-strict-aliasing $(CFG_DEFS) \
             -Ishim -I$(COCOS) -I$(COCOS)/Support -I$(KAZMATH)/include -I$(GCC_INC)
OBJCFLAGS := $(COMMON) -std=gnu99 -fobjc-runtime=gcc -fconstant-string-class=NSConstantString -fblocks -fcommon \
             -include shim/RefPrefix.h -I$(BUILD)/game -I$(BOOTSTRAP) $(TITLES) \
             -Wno-deprecated-declarations -Wno-objc-root-class -Wno-unused-value -Wno-format \
             -Wno-pointer-to-int-cast -Wno-incompatible-pointer-types -Wno-objc-property-no-attribute \
             -Wno-int-conversion -Wno-shorten-64-to-32 -Wno-objc-protocol-method-implementation \
             -Wno-tautological-pointer-compare -Wno-enum-conversion -Wno-incomplete-implementation \
             -Wno-objc-property-implementation -Wno-receiver-forward-class -Wno-objc-method-access \
             -Wno-compare-distinct-pointer-types -Wno-objc-missing-super-calls
# (What remains on a build are warnings about the original's own arithmetic:
# abs() applied to floats in kazmath, and a constant 0.1 stored in an integer.
# Both are part of how the game behaves.)
CFLAGS    := $(COMMON) -std=gnu99 -Wno-pointer-to-int-cast

GAME_SRC  := AppDelegate.m Collectible.m Constants.m GameObject.m GameState.m Hazard.m Helpers.m \
             Level.m MainMenu.m ParticleDust.m Player.m Projectile.m Score.m WhaleyHud.m WhaleyScene.m
GAME_HDR  := AppDelegate.h Collectible.h Constants.h GameObject.h GameState.h Hazard.h \
             Helpers.h Level.h MainMenu.h ParticleDust.h Player.h Projectile.h Score.h WhaleyHud.h WhaleyScene.h
BOOT_SRC  := Whaley2010SceneDelegate.m GameContainerController.m

# cocos2d sources compiled unmodified.  Left out: classes that exist only to
# talk to the GPU or decode images (replaced by src/cc_stubs.m) and node
# types the game never instantiates.
COCOS_SRC := cocos2d.m CCNode.m CCScene.m CCLayer.m CCSprite.m CCSpriteBatchNode.m CCSpriteFrame.m \
             CCSpriteFrameCache.m CCAnimation.m CCAnimationCache.m CCAction.m CCActionInterval.m \
             CCActionInstant.m CCActionEase.m CCActionCamera.m CCActionGrid.m CCActionGrid3D.m \
             CCActionTiledGrid.m CCActionPageTurn3D.m CCGrid.m CCGrabber.m CCActionManager.m CCScheduler.m \
             CCDirector.m CCTransition.m CCTMXTiledMap.m CCTMXLayer.m CCTMXObjectGroup.m CCTMXXMLParser.m \
             CCLabelBMFont.m CCParticleSystem.m CCParticleSystemQuad.m CCParticleExamples.m \
             CCParticleBatchNode.m CCTextureAtlas.m CCCamera.m CCAtlasNode.m CCLabelAtlas.m \
             CCConfiguration.m ccGLStateCache.m ccFPSImages.m ccDeprecated.m \
             Platforms/iOS/CCDirectorIOS.m Platforms/iOS/CCTouchDispatcher.m Platforms/iOS/CCTouchHandler.m \
             Support/CCArray.m Support/ccCArray.m Support/CGPointExtension.m Support/TransformUtils.m \
             Support/CCFileUtils.m Support/ZipUtils.m Support/CCVertex.m
COCOS_C   := Support/base64.c Support/ccUtils.c
KAZ_C     := $(notdir $(wildcard $(KAZMATH)/src/*.c)) GL/mat4stack.c GL/matrix.c

SHIM_SRC  := shim/ref_runtime.m shim/ref_string.m shim/ref_collections.m shim/ref_misc.m \
             shim/ref_coregraphics.m shim/ref_uikit.m shim/ref_audio.m src/cc_stubs.m
SHIM_C    := shim/gl_stub.c shim/blocks_stub.c shim/ref_trig.c
DRIVER    ?= src/driver.m

OBJS := $(addprefix $(BUILD)/obj/game/,$(GAME_SRC:.m=.o)) \
        $(addprefix $(BUILD)/obj/bootstrap/,$(BOOT_SRC:.m=.o)) \
        $(addprefix $(BUILD)/obj/cocos2d/,$(COCOS_SRC:.m=.o)) \
        $(addprefix $(BUILD)/obj/cocos2d/,$(COCOS_C:.c=.o)) \
        $(addprefix $(BUILD)/obj/kazmath/,$(KAZ_C:.c=.o)) \
        $(addprefix $(BUILD)/obj/,$(SHIM_SRC:.m=.o)) \
        $(addprefix $(BUILD)/obj/,$(SHIM_C:.c=.o)) \
        $(addprefix $(BUILD)/obj/,$(DRIVER:.m=.o))

# make V=1 shows the compiler commands
ifndef V
.SILENT:
endif

all: $(PROGRAM)

# ---- playing the scenarios ----

NAMES     := $(basename $(notdir $(sort $(wildcard $(RECORDINGS)/scenarios/*.txt))))
PLAYED    := $(NAMES:%=$(BUILD)/traces/%.trace)

$(BUILD)/traces/%.trace: $(RECORDINGS)/scenarios/%.txt $(PROGRAM)
	@mkdir -p $(dir $@)
	$(PROGRAM) --resources $(RESOURCES) --quiet $< $@.part
	mv $@.part $@

check: $(PLAYED)
	fail=0; \
	for n in $(NAMES); do \
	    if [ ! -f $(RECORDINGS)/traces/$$n.trace.gz ]; then echo "NO TRACE   $$n"; fail=1; \
	    elif gzip -dc $(RECORDINGS)/traces/$$n.trace.gz | cmp -s - $(BUILD)/traces/$$n.trace; then echo "same       $$n"; \
	    else echo "DIFFERENT  $$n"; fail=1; fi; \
	done; \
	for t in $(RECORDINGS)/traces/*.trace.gz; do \
	    n=$$(basename $$t .trace.gz); \
	    [ -f $(RECORDINGS)/scenarios/$$n.txt ] || { echo "NO SCENARIO $$n"; fail=1; }; \
	done; \
	if [ $$fail = 0 ]; then echo "the original reproduces every stored trace"; else exit 1; fi

record: $(PLAYED)
	for n in $(NAMES); do gzip -9nc $(BUILD)/traces/$$n.trace > $(RECORDINGS)/traces/$$n.trace.gz; echo "recorded $$n"; done

$(PROGRAM): $(OBJS)
	$(CC) -rdynamic -o $@ $(OBJS) -L$(GCC_LIB) -lobjc -lz -lm
	echo "built $@"

# The game sources, with the instance variables the modern runtime would
# synthesize declared explicitly (see prep_sources.py).
$(BUILD)/game/.stamp: prep_sources.py Makefile $(addprefix $(ORIG)/,$(GAME_SRC) $(GAME_HDR))
	python3 prep_sources.py $(ORIG) $(BUILD)/game $(GAME_HDR) $(GAME_SRC)
	touch $@

$(BUILD)/obj/game/%.o: $(BUILD)/game/.stamp
	@mkdir -p $(dir $@)
	$(CC) $(OBJCFLAGS) -c $(BUILD)/game/$*.m -o $@

$(BUILD)/obj/bootstrap/%.o: $(BOOTSTRAP)/%.m $(BUILD)/game/.stamp
	@mkdir -p $(dir $@)
	$(CC) $(OBJCFLAGS) -c $< -o $@

$(BUILD)/obj/cocos2d/%.o: $(COCOS)/%.m $(BUILD)/game/.stamp
	@mkdir -p $(dir $@)
	$(CC) $(OBJCFLAGS) -c $< -o $@

$(BUILD)/obj/cocos2d/%.o: $(COCOS)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/obj/kazmath/%.o: $(KAZMATH)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/obj/%.o: %.m $(BUILD)/game/.stamp
	@mkdir -p $(dir $@)
	$(CC) $(OBJCFLAGS) -c $< -o $@

$(BUILD)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all check record clean

# Gray Whale, and Ms Gray Whale-Clooney.
#
# At the top are the games: "make" with the name of one builds it and starts it. At the bottom are the tests, which run on
# this machine and in Docker. "make" by itself lists both, from the lines with two #. INSTRUCTIONS.MD says what each game
# needs, and how it is played.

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
##   make whaley2010                the original of 2010: writes the Xcode project, and opens it
##   make whale-clooney             Ms Gray Whale-Clooney, in a window
##   make whale-clooney-web         ... in the browser
##
##   ARGS="--level 3" hands options to a game. make build/bin/gray-whale-c-raylib only builds it.
##
# ======================================================================================================================

ARGS     ?=
PROGRAMS := gray-whale-c-raylib gray-whale-c-text gray-whale-c-runs gray-whale-objfw-raylib gray-whale-objfw-sdl \
            gray-whale-scala-s2d whale-clooney

.PHONY: help $(PROGRAMS) gray-whale-idris whaley2010 gray-whale-c-web gray-whale-scala-web whale-clooney-web FORCE

$(PROGRAMS): %: build/bin/%
	build/bin/$@ $(ARGS)

# You play, and Idris steps in: see IDRIS.MD. "make -C Idris watch" is the other way round.
gray-whale-idris:
	$(call needs,idris2,brew install idris2)
	$(MAKE) -C Idris play

whaley2010: xcode-project
	open Apps/Whaley.xcodeproj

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

# The original of 2010 without a display, on Linux only
build/bin/gray-whale-objc-headless: FORCE
	$(MAKE) -C Objective-C/Harness
	$(call into_bin,../objc-headless/$(@F))

# ======================================================================================================================
##
## WHAT ELSE THERE IS
##
##   make gray-whale-c-runs         looks at the games in ARGS=runs.sqlite, which ARGS="--record runs.sqlite" has kept
##   make gray-whale-c-pages        only builds the page: build/gray-whale-c-pages
##   make whaley-pages              ... of the Scala version: Scala/target/pages
##   make whale-clooney-pages       ... of Ms Gray Whale-Clooney: build/pages
##   make whaley-pages-publish      tests the page of the Scala version, and puts it on GitHub Pages
##   make web-server                serves the Scala version at http://localhost:9000, from Docker
##   make whaley-query              asks a running game, with the command line tool in Swift, in Docker
##   make xcode-project             writes Apps/Whaley.xcodeproj
##   make format                    formats the Swift
##   make format-objc               ... and the Objective-C of the Swift package
##
# ======================================================================================================================

.PHONY: gray-whale-c-pages whaley-pages whale-clooney-pages wasm whaley-pages-publish web-server whaley-query \
  xcode-project format format-objc

gray-whale-c-pages:
	$(call needs,emcmake,brew install emscripten)
	emcmake cmake -S C -B build/c-web -DCMAKE_BUILD_TYPE=Release -DWHALEY_FRONTEND=ON -DPLATFORM=Web -DBUILD_TESTING=OFF
	cmake --build build/c-web --parallel --target gray-whale-c-raylib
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
	cmake --build build/whale-clooney-web --parallel --target whale-clooney
	mkdir -p build/pages
	cp build/whale-clooney-web/whale-clooney.html build/pages/index.html
	cp build/whale-clooney-web/whale-clooney.js build/whale-clooney-web/whale-clooney.wasm \
		build/whale-clooney-web/whale-clooney.data build/pages/
	touch build/pages/.nojekyll

whaley-pages-publish: test-pages
	"$(PYTHON)" python/whaley.py web publish

web-server:
	docker compose up --build db server

whaley-query:
	docker compose --profile cli run --rm whaley-cli query $(ARGS)

xcode-project:
	$(call needs,xcodegen,brew install xcodegen)
	bash Objective-C/Whaley2010/verify-engine.sh
	cd Apps && xcodegen generate

format:
	swift format . --recursive --in-place

format-objc:
	find Sources -type f \( -name '*.h' -o -name '*.m' \) -exec clang-format -i {} +

# ======================================================================================================================
##
## THE TESTS. "make test" runs them on this machine, and "make test-docker" in Docker, on Linux.
##
##   make test-swift                the general Swift package: Package.swift
##   make test-swift-stadium        the Swift package of Ms Gray Whale-Clooney: Whale-Clooney/Package.swift
##   make test-clooney              ... and her game in C
##   make test-c                    Gray Whale in C, held to 42 recorded games of the original
##   make test-objfw                ... in Objective-C on ObjFW
##   make test-scala                ... in Scala: on the JVM, on Node and native
##   make test-idris                ... in Idris, with its proofs
##   make test-python               the Python tools, and that raylib and S2D are complete
##   make test-objc                 the original of 2010 itself. This takes Linux, so on a Mac it is for Docker.
##   make test-ios                  ... for iOS, as an unsigned archive. This takes a Mac.
##
##   make test-docker-swift         runs one of them in Docker. All but test-ios are there.
##   make test-pages                the page of the Scala version, in Chrome
##   make test-web-server           what "make web-server" serves, while it runs
##
##   With -k, "make test" goes on after a failure.
##
# ======================================================================================================================

EVERYWHERE := python c clooney objfw swift swift-stadium idris scala
ON_LINUX   := $(EVERYWHERE) objc
ON_A_MAC   := $(EVERYWHERE) ios

.PHONY: test test-docker $(ON_LINUX:%=test-%) test-ios $(ON_LINUX:%=test-docker-%) test-pages test-web-server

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

test-objfw:
	$(MAKE) -C ObjFW check

test-scala:
	"$(PYTHON)" python/whaley.py sbt -- check coreNative/test

test-idris:
	$(call needs,idris2,brew install idris2)
	$(MAKE) -C Idris check

# Plays every scenario on the original: does it still do what is on record?
test-objc:
	$(if $(MAC),@echo "Without a display the original only runs on Linux: make test-docker-objc" >&2; exit 1)
	$(MAKE) -C Objective-C/Harness check

test-ios:
	bash Objective-C/Whaley2010/check-appstore-archive.sh

test-clooney:
	$(call needs,cmake,brew install cmake)
	cmake -S Whale-Clooney/Engine -B build/whale-clooney -DCMAKE_BUILD_TYPE=RelWithDebInfo
	cmake --build build/whale-clooney --parallel
	ctest --test-dir build/whale-clooney --output-on-failure --parallel 4
	"$(PYTHON)" -I Whale-Clooney/Records/Skins/audit_packages.py

test-python:
	"$(PYTHON)" python/whaley.py test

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

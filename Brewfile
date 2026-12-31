# What the projects take from Homebrew, on a Mac or on Linux:
#
#     brew bundle                      all of it
#     brew install cmake               the one that most games need
#     brew pin scala idris2            so that an upgrade of something else does not move them
#
# hub.toml has the versions and the licences, and "make hub-check" holds this list to it. clang, Swift and SQLite come with Xcode, or with
# "xcode-select --install". raylib is in Vendor. Docker and Xcode have installers of their own: README.MD.

# ---- the games in C ----

brew "cmake"            # Gray Whale, Ms Gray Whale-Clooney, the desks, and the hub
brew "emscripten"       # their pages for the web
brew "python"           # bakes the pictures, and runs tests

# ---- the version of 2010 for ObjFW ----

brew "objfw"
brew "sdl3"             # its window, if it is not raylib's
brew "sdl3_mixer"

# ---- Scala: S2D and the web ----

brew "openjdk@17"       # for sbt, which python/whaley.py fetches
brew "llvm"             # compiles what Scala Native writes
brew "sdl2-compat"
brew "sdl2_mixer"
brew "glew"
brew "node"             # tests the web page

# ---- SlopBlaster ----

brew "openjdk@25"       # "make gen" sets JAVA_HOME to it, unless JAVA_HOME already says where another Java is
brew "scala"            # writes a game's C, SQL and Idris from its schema. If it is not 3.10, "make gen FETCH_SCALA=1" takes the one that
                        # SlopBlaster/versions.mk names as its makers pack it, into SlopBlaster/build/tools
brew "sqlite"           # 3.25 or later. The one of the Mac does it as well.
brew "pkgconf"          # tells a compiler where SQLite and SDL are

# ---- only for comparisons ----

# No game needs this one, and neither does "make test".
brew "postgresql@18"    # "make test-postgres" asks it what SQLite is asked at the desks. The web server has one in its container.

# ---- proofs ----

brew "idris2"           # Idris 2, 0.8: what is proven about the games, and the games that Idris plays

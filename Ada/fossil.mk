# Builds Fossil from its source in Vendor/fossil, as a program of its own. The desks open the timeline of their checkpoints with it: "make fossil".
# In Xcode the app for a Mac has it built like this as well, by fossil.sh beside this file.
#
#     make -f Ada/fossil.mk TO=build/fossil
#
# From the top of the repository. TO is the folder for all that is made, and in the end for the program, TO/fossil. Nothing is written into Vendor.
#
# Fossil has a script that asks a system what it has, and writes such a file. Here that is known: a Mac, or Linux. OpenSSL is left out, because this
# Fossil serves nobody but the computer that it is on.

TO ?= build/fossil

# What it is to run on, and what this is built on. Those are two compilers only if one of them has options for another processor.
CC           := $(if $(filter default undefined,$(origin CC)),cc,$(CC))
CC_FOR_BUILD ?= cc
OPTIMIZE     ?= -Os

SRCDIR        := Vendor/fossil/src
SRCDIR_extsrc := Vendor/fossil/extsrc
SRCDIR_tools  := Vendor/fossil/tools
OBJDIR        := $(TO)/objects
APPNAME       := $(TO)/fossil
E             :=

BCC      := $(CC_FOR_BUILD)
BCCFLAGS := -w
TCC      := $(CC)
CFLAGS_INCLUDE := -I$(SRCDIR) -I$(SRCDIR_extsrc)
TCCFLAGS := $(OPTIMIZE) -w -DFOSSIL_DYNAMIC_BUILD=1 -DUSE_PREAD=1
LIB      := -lz -lm $(if $(filter Darwin,$(shell uname -s)),-liconv)

# The names are those that Fossil's own rules, below, ask for. It takes the SQLite and the line editing that it brings, and no encryption.
SQLITE3_ORIGIN      := 0
USE_SYSTEM_SQLITE   := 0
USE_LINENOISE       := 1
USE_SEE             := 0
MAKE_COMPILATION_DB := no

.DEFAULT_GOAL := $(APPNAME)

include $(SRCDIR)/main.mk

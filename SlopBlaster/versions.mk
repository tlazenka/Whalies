# What SlopBlaster is written against. ../Brewfile installs these on a Mac, "make doctor" says what a machine has, and
# the GitHub workflow fetches exactly these.

JDK_VERSION    := 25
SCALA_VERSION  := 3.10.1
IDRIS_VERSION  := 0.8.0
RAYLIB_VERSION := 6.2

# Where Scala's makers have it packed, for a Mac and for Linux, each with its checksum beside it.
SCALA_RELEASES := https://github.com/scala/scala3/releases/download

# SQLite: any from this one on. It is the first with window functions, and the SQL here is held to it.
SQLITE_OLDEST     := 3.25.0
SQLITE_OLDEST_ZIP := https://www.sqlite.org/2018/sqlite-amalgamation-3250000.zip

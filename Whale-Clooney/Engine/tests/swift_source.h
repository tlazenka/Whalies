// The Swift the engine ports, read from the app's sources: no Swift runs on Linux to compare against, so the tests pin
// the text of each declaration a port follows, and a change there fails until it is ported.
//
// StadiumKit's RealityKit scenes (Views/StadiumScene, VenueScene, PeopleScene and ConstructedModels) left the tree when
// the raylib front end took their place. Comments here and in the engine still name them as the source a
// port was made from: they are in the history up to commit d664e7e. Nothing pins them any more. What they drew is held
// by the golden frames (tests/frames), the baked assets and the numbers these tests transcribed from them.

#ifndef STADIUM_SWIFT_SOURCE_H
#define STADIUM_SWIFT_SOURCE_H

#include <stdbool.h>

/// A Swift declaration's text: from the first line that starts with `start` to the brace closing it at the same
/// indentation (a signature may run over several lines), or the property's lines up to its closing bracket, or that
/// one line for a one-line function. NULL when the file or the line is missing; free the result.
char *swift_declaration(const char *relative, const char *start);

/// One pinned declaration: a file under Whale-Clooney, the start of its first line and its text's SHA-256.
typedef struct swift_pin {
    const char *file, *start, *sha256;
} swift_pin;

/// CHECKs every pin, naming the port to update when one fails.
void swift_check_pins(const swift_pin *pins, int count);

/// How many times `text` appears in a Swift file under Whale-Clooney; -1 when the file is missing.
int swift_occurrences(const char *relative, const char *text);

/// One pinned value: a file under Whale-Clooney, and a line of it printed from up to six of the engine's constants
/// (%d for counts, %g otherwise). A pin holds when that text is in the file exactly once, so a constant changed on
/// either side fails it.
typedef struct swift_value {
    const char *file, *format;
    double values[6];
} swift_value;

/// CHECKs every value pin, naming the constant to update when one fails.
void swift_check_values(const swift_value *values, int count);

/// The digest SkinPins.swift pins for a package, as the package audit reads it.
bool swift_package_pin(const char *package, char out[65]);

/// The fractional decimal literals in a span of source, in order, a repeat of the one before counted once: a port that
/// slips or reorders a number no longer reads as the Swift does.
int swift_decimals(const char *text, float *out, int cap);

/// A Swift declaration and the port's function that follows it (each by the start of its first line).
typedef struct literal_pair {
    const char *swift, *swift_start, *port, *port_start;
} literal_pair;

/// CHECKs that each port's decimal literals are its Swift's, in order.
void swift_literal_parity(const literal_pair *pairs, int count);

#endif

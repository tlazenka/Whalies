// A small JSON reader and writer for recordings, parameters and fixtures. The writer is compact and sorts keys,
// like JSONEncoder with .sortedKeys; doubles use the shortest text that reads back exactly. Not part of the
// simulation: the core never reads files.

#ifndef STADIUM_JSON_H
#define STADIUM_JSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum sc_json_type {
    SC_JSON_NULL,
    SC_JSON_BOOL,
    SC_JSON_NUMBER,
    SC_JSON_STRING,
    SC_JSON_ARRAY,
    SC_JSON_OBJECT
} sc_json_type;

typedef struct sc_json sc_json;

struct sc_json {
    sc_json_type type;
    bool boolean;
    /// Numbers: whether the text was an integer that fits int64, its value, and the number as a double.
    bool is_integer;
    int64_t integer;
    double number;
    /// A single-precision value: written with the shortest text that reads back as the same float.
    bool single;
    char *string;
    /// Arrays and objects: their elements, and for objects the key of each.
    int count, capacity;
    sc_json **items;
    char **keys;
};

/// Parses a whole document; returns NULL and writes a message on failure.
sc_json *sc_json_parse(const char *text, size_t length, char *error, size_t error_size);
/// Reads and parses a file; returns NULL and writes a message on failure.
sc_json *sc_json_read_file(const char *path, char *error, size_t error_size);
void sc_json_free(sc_json *j);

/// The value for a key, or NULL.
const sc_json *sc_json_get(const sc_json *object, const char *key);
static inline const sc_json *sc_json_at(const sc_json *array, int i) { return array->items[i]; }

// Building documents to write.
sc_json *sc_json_null(void);
sc_json *sc_json_bool(bool v);
sc_json *sc_json_int(int64_t v);
sc_json *sc_json_double(double v);
/// A float written with the shortest text that reads back as the same float ("0.1", not "0.10000000149011612").
sc_json *sc_json_float(float v);
sc_json *sc_json_string(const char *s);
sc_json *sc_json_array(void);
sc_json *sc_json_object(void);
/// Appends and takes ownership of value.
void sc_json_append(sc_json *array, sc_json *value);
/// Sets and takes ownership of value; keys are written in sorted order whatever order they were set in.
void sc_json_set(sc_json *object, const char *key, sc_json *value);

/// Compact text with sorted keys; the caller frees it.
char *sc_json_write(const sc_json *j);
/// The same with two-space indents and a final newline, as Python's json.dumps(indent=2, sort_keys=True) writes it.
char *sc_json_write_pretty(const sc_json *j);
/// The shortest decimal text that reads back as exactly v, always with a fractional part or exponent ("1.0", "0.25").
void sc_json_format_double(double v, char *out, size_t size);
/// The same for a float: the shortest text that reads back as exactly v in single precision.
void sc_json_format_float(float v, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif

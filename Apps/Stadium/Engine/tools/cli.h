// Shared pieces of the stadium and whalekart commands: Swift-compatible integer parsing, the option loop's rules,
// failure messages, and file reading that reports errors the way Foundation words them.

#ifndef STADIUM_CLI_H
#define STADIUM_CLI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// Sets the name that prefixes failure messages ("stadium: ...").
void cli_name(const char *name);
/// Writes "<name>: <message>" to standard error and exits with the status (2 for usage, 1 for I/O).
_Noreturn void cli_fail(int status, const char *format, ...);
/// Swift's Int(text) and Int64(text): an optional sign, then decimal digits, within 64 bits.
bool cli_int(const char *text, int64_t *out);
/// Out of memory is fatal for these commands.
void *cli_alloc(size_t count, size_t size);

/// One parsed command line. Value options keep their text; flags are present or not.
typedef struct cli_options {
    int count;
    const char *names[32];
    const char *values[32];
} cli_options;

/// True when any argument is --help or -h, wherever it appears.
bool cli_wants_help(int argc, char **argv);
/// Parses as the Swift commands do: each name once, value options need a value that is neither empty nor an option.
/// flags_only lists the flags; unknown(name) is called for any other argument and must not return.
void cli_parse(int argc, char **argv, const char *const *value_options, const char *const *flags, void (*unknown)(const char *name),
               cli_options *out);
/// The value of an option, NULL when absent; flags give "".
const char *cli_get(const cli_options *o, const char *name);

typedef enum cli_read_error {
    CLI_READ_OK = 0,
    /// The file could not be opened or read; the message is Foundation's.
    CLI_READ_FILE,
    /// The file is not JSON.
    CLI_READ_JSON
} cli_read_error;

/// Reads and parses a JSON file. On failure, message holds Foundation's wording for the error.
struct sc_json *cli_read_json(const char *path, cli_read_error *error, char *message, size_t size);
/// Foundation's wording for a file that could not be written.
void cli_write_description(const char *path, char *out, size_t size);
/// Foundation's localized description of a decoding failure reported by the C decoder.
const char *cli_decoding_description(const char *decoder_message);

#endif

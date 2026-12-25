#include "cli.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/json.h"

static const char *program = "stadium";

void cli_name(const char *name) { program = name; }

_Noreturn void cli_fail(int status, const char *format, ...) {
    fflush(stdout);
    fprintf(stderr, "%s: ", program);
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(status);
}

bool cli_int(const char *text, int64_t *out) {
    const char *p = text;
    bool negative = false;
    if (*p == '+' || *p == '-') {
        negative = *p == '-';
        p++;
    }
    if (*p == '\0') {
        return false;
    }
    uint64_t limit = negative ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX, value = 0;
    for (; *p; p++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        uint64_t digit = (uint64_t)(*p - '0');
        if (value > (limit - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    if (negative) {
        *out = value == (uint64_t)INT64_MAX + 1 ? INT64_MIN : -(int64_t)value;
    } else {
        *out = (int64_t)value;
    }
    return true;
}

void *cli_alloc(size_t count, size_t size) {
    void *p = calloc(count > 0 ? count : 1, size);
    if (!p) {
        cli_fail(1, "Not enough memory for %zu ticks.", count);
    }
    return p;
}

bool cli_wants_help(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            return true;
        }
    }
    return false;
}

static bool listed(const char *const *list, const char *name) {
    for (; *list; list++) {
        if (strcmp(*list, name) == 0) {
            return true;
        }
    }
    return false;
}

void cli_parse(int argc, char **argv, const char *const *value_options, const char *const *flags, void (*unknown)(const char *name),
               cli_options *out) {
    out->count = 0;
    const char *seen[64];
    int seen_count = 0;
    int i = 1;
    while (i < argc) {
        const char *name = argv[i];
        for (int k = 0; k < seen_count; k++) {
            if (strcmp(seen[k], name) == 0) {
                cli_fail(2, "Duplicate option %s.", name);
            }
        }
        if (seen_count < 64) {
            seen[seen_count++] = name;
        }
        if (listed(value_options, name)) {
            if (i + 1 >= argc || strncmp(argv[i + 1], "--", 2) == 0 || argv[i + 1][0] == '\0') {
                cli_fail(2, "Missing value for %s.", name);
            }
            out->names[out->count] = name;
            out->values[out->count] = argv[i + 1];
            out->count++;
            i += 2;
        } else if (listed(flags, name)) {
            out->names[out->count] = name;
            out->values[out->count] = "";
            out->count++;
            i += 1;
        } else {
            unknown(name);
            exit(2);
        }
    }
}

const char *cli_get(const cli_options *o, const char *name) {
    for (int i = 0; i < o->count; i++) {
        if (strcmp(o->names[i], name) == 0) {
            return o->values[i];
        }
    }
    return NULL;
}

/// Foundation names the file by its last path component.
static const char *last_component(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash && slash[1] ? slash + 1 : path;
}

sc_json *cli_read_json(const char *path, cli_read_error *error, char *message, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        const char *name = last_component(path);
        if (errno == ENOENT) {
            snprintf(message, size, "The file \u201c%s\u201d couldn\u2019t be opened because there is no such file.", name);
        } else if (errno == EACCES) {
            snprintf(message, size, "The file \u201c%s\u201d couldn\u2019t be opened because you don\u2019t have permission to view it.", name);
        } else {
            snprintf(message, size, "The file \u201c%s\u201d couldn\u2019t be opened.", name);
        }
        *error = CLI_READ_FILE;
        return NULL;
    }
    size_t length = 0, capacity = 65536;
    char *text = malloc(capacity);
    size_t n;
    while (text && (n = fread(text + length, 1, capacity - length, f)) > 0) {
        length += n;
        if (length == capacity) {
            char *grown = realloc(text, capacity * 2);
            if (!grown) {
                free(text);
                text = NULL;
                break;
            }
            text = grown;
            capacity *= 2;
        }
    }
    bool failed = ferror(f) != 0 || !text;
    fclose(f);
    if (failed) {
        free(text);
        snprintf(message, size, "The file \u201c%s\u201d couldn\u2019t be opened.", last_component(path));
        *error = CLI_READ_FILE;
        return NULL;
    }
    char ignored[256];
    sc_json *j = sc_json_parse(text, length, ignored, sizeof ignored);
    free(text);
    if (!j) {
        snprintf(message, size, "The given data was not valid JSON.");
        *error = CLI_READ_JSON;
        return NULL;
    }
    *error = CLI_READ_OK;
    return j;
}

void cli_write_description(const char *path, char *out, size_t size) {
    snprintf(out, size, "The file \u201c%s\u201d couldn\u2019t be saved.", last_component(path));
}

const char *cli_decoding_description(const char *decoder_message) {
    // A capacity this build cannot hold has no Swift counterpart: say which.
    if (strstr(decoder_message, "this build")) {
        return decoder_message;
    }
    // keyNotFound and valueNotFound read as missing data; type mismatches as data in the wrong format.
    if (strncmp(decoder_message, "missing", 7) == 0) {
        return "The data couldn\u2019t be read because it is missing.";
    }
    return "The data couldn\u2019t be read because it isn\u2019t in the correct format.";
}

// JSON for recordings, parameters and fixtures (see stadium/json.h).

#include "stadium/json.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// MARK: Values

static sc_json *make(sc_json_type type) {
    sc_json *j = calloc(1, sizeof(sc_json));
    if (!j) {
        abort();
    }
    j->type = type;
    return j;
}

sc_json *sc_json_null(void) { return make(SC_JSON_NULL); }

sc_json *sc_json_bool(bool v) {
    sc_json *j = make(SC_JSON_BOOL);
    j->boolean = v;
    return j;
}

sc_json *sc_json_int(int64_t v) {
    sc_json *j = make(SC_JSON_NUMBER);
    j->is_integer = true;
    j->integer = v;
    j->number = (double)v;
    return j;
}

sc_json *sc_json_double(double v) {
    sc_json *j = make(SC_JSON_NUMBER);
    j->number = v;
    return j;
}

sc_json *sc_json_float(float v) {
    sc_json *j = make(SC_JSON_NUMBER);
    j->number = (double)v;
    j->single = true;
    return j;
}

static char *copy_string(const char *s, size_t n) {
    char *c = malloc(n + 1);
    if (!c) {
        abort();
    }
    memcpy(c, s, n);
    c[n] = '\0';
    return c;
}

sc_json *sc_json_string(const char *s) {
    sc_json *j = make(SC_JSON_STRING);
    j->string = copy_string(s, strlen(s));
    return j;
}

sc_json *sc_json_array(void) { return make(SC_JSON_ARRAY); }

sc_json *sc_json_object(void) { return make(SC_JSON_OBJECT); }

static void reserve(sc_json *j) {
    if (j->count < j->capacity) {
        return;
    }
    j->capacity = j->capacity ? j->capacity * 2 : 8;
    j->items = realloc(j->items, sizeof(sc_json *) * (size_t)j->capacity);
    if (j->type == SC_JSON_OBJECT) {
        j->keys = realloc(j->keys, sizeof(char *) * (size_t)j->capacity);
    }
    if (!j->items || (j->type == SC_JSON_OBJECT && !j->keys)) {
        abort();
    }
}

void sc_json_append(sc_json *array, sc_json *value) {
    reserve(array);
    array->items[array->count++] = value;
}

void sc_json_set(sc_json *object, const char *key, sc_json *value) {
    for (int i = 0; i < object->count; i++) {
        if (strcmp(object->keys[i], key) == 0) {
            sc_json_free(object->items[i]);
            object->items[i] = value;
            return;
        }
    }
    reserve(object);
    object->keys[object->count] = copy_string(key, strlen(key));
    object->items[object->count++] = value;
}

void sc_json_free(sc_json *j) {
    if (!j) {
        return;
    }
    for (int i = 0; i < j->count; i++) {
        sc_json_free(j->items[i]);
        if (j->keys) {
            free(j->keys[i]);
        }
    }
    free(j->items);
    free(j->keys);
    free(j->string);
    free(j);
}

const sc_json *sc_json_get(const sc_json *object, const char *key) {
    if (!object || object->type != SC_JSON_OBJECT) {
        return NULL;
    }
    for (int i = 0; i < object->count; i++) {
        if (strcmp(object->keys[i], key) == 0) {
            return object->items[i];
        }
    }
    return NULL;
}

// MARK: Reading

typedef struct parser {
    const char *at, *end;
    char *error;
    size_t error_size;
    bool failed;
    int depth;
} parser;

static void fail(parser *p, const char *format, ...) {
    if (p->failed) {
        return;
    }
    p->failed = true;
    if (p->error && p->error_size) {
        va_list args;
        va_start(args, format);
        vsnprintf(p->error, p->error_size, format, args);
        va_end(args);
    }
}

static void skip_space(parser *p) {
    while (p->at < p->end && (*p->at == ' ' || *p->at == '\t' || *p->at == '\n' || *p->at == '\r')) {
        p->at++;
    }
}

typedef struct text_buffer {
    char *data;
    size_t length, capacity;
} text_buffer;

static void put(text_buffer *b, const char *s, size_t n) {
    if (b->length + n + 1 > b->capacity) {
        size_t next = b->capacity ? b->capacity * 2 : 64;
        while (next < b->length + n + 1) {
            next *= 2;
        }
        b->data = realloc(b->data, next);
        if (!b->data) {
            abort();
        }
        b->capacity = next;
    }
    memcpy(b->data + b->length, s, n);
    b->length += n;
    b->data[b->length] = '\0';
}

static void put_char(text_buffer *b, char c) { put(b, &c, 1); }

static void put_utf8(text_buffer *b, uint32_t cp) {
    char out[4];
    if (cp < 0x80) {
        out[0] = (char)cp;
        put(b, out, 1);
    } else if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        put(b, out, 2);
    } else if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        put(b, out, 3);
    } else {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        put(b, out, 4);
    }
}

static int hex4(parser *p, uint32_t *out) {
    if (p->end - p->at < 4) {
        return 0;
    }
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p->at[i];
        v <<= 4;
        if (c >= '0' && c <= '9') {
            v |= (uint32_t)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            v |= (uint32_t)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            v |= (uint32_t)(c - 'A' + 10);
        } else {
            return 0;
        }
    }
    p->at += 4;
    *out = v;
    return 1;
}

static char *parse_string(parser *p) {
    // The opening quote has been consumed.
    text_buffer b = {0};
    put(&b, "", 0);
    while (p->at < p->end && *p->at != '"') {
        unsigned char c = (unsigned char)*p->at++;
        if (c < 0x20) {
            fail(p, "control character in a string");
            break;
        }
        if (c != '\\') {
            put_char(&b, (char)c);
            continue;
        }
        if (p->at >= p->end) {
            break;
        }
        char e = *p->at++;
        switch (e) {
            case '"':
                put_char(&b, '"');
                break;
            case '\\':
                put_char(&b, '\\');
                break;
            case '/':
                put_char(&b, '/');
                break;
            case 'b':
                put_char(&b, '\b');
                break;
            case 'f':
                put_char(&b, '\f');
                break;
            case 'n':
                put_char(&b, '\n');
                break;
            case 'r':
                put_char(&b, '\r');
                break;
            case 't':
                put_char(&b, '\t');
                break;
            case 'u': {
                uint32_t cp;
                if (!hex4(p, &cp)) {
                    fail(p, "bad \\u escape");
                    break;
                }
                if (cp >= 0xD800 && cp < 0xDC00 && p->end - p->at >= 6 && p->at[0] == '\\' && p->at[1] == 'u') {
                    parser look = *p;
                    look.at += 2;
                    uint32_t low;
                    if (hex4(&look, &low) && low >= 0xDC00 && low < 0xE000) {
                        p->at = look.at;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    }
                }
                put_utf8(&b, cp);
                break;
            }
            default:
                fail(p, "bad escape \\%c", e);
                break;
        }
    }
    if (p->at >= p->end) {
        fail(p, "unterminated string");
    } else {
        p->at++;
    }
    return b.data;
}

static sc_json *parse_value(parser *p);

static sc_json *parse_number(parser *p) {
    const char *start = p->at;
    bool integral = true;
    if (p->at < p->end && *p->at == '-') {
        p->at++;
    }
    while (p->at < p->end) {
        char c = *p->at;
        if (c >= '0' && c <= '9') {
            p->at++;
        } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
            integral = false;
            p->at++;
        } else {
            break;
        }
    }
    size_t n = (size_t)(p->at - start);
    if (n == 0 || n > 64) {
        fail(p, "bad number");
        return NULL;
    }
    char text[72];
    memcpy(text, start, n);
    text[n] = '\0';
    sc_json *j = make(SC_JSON_NUMBER);
    char *stop;
    j->number = strtod(text, &stop);
    if (*stop != '\0') {
        fail(p, "bad number '%s'", text);
    }
    if (integral) {
        errno = 0;
        long long v = strtoll(text, &stop, 10);
        if (errno == 0 && *stop == '\0') {
            j->is_integer = true;
            j->integer = v;
        }
    }
    return j;
}

static bool literal(parser *p, const char *word) {
    size_t n = strlen(word);
    if ((size_t)(p->end - p->at) >= n && memcmp(p->at, word, n) == 0) {
        p->at += n;
        return true;
    }
    return false;
}

static sc_json *parse_value(parser *p) {
    skip_space(p);
    if (p->at >= p->end) {
        fail(p, "unexpected end of the document");
        return NULL;
    }
    if (++p->depth > 200) {
        fail(p, "nested too deeply");
        return NULL;
    }
    sc_json *j = NULL;
    char c = *p->at;
    if (c == '{') {
        p->at++;
        j = make(SC_JSON_OBJECT);
        skip_space(p);
        if (p->at < p->end && *p->at == '}') {
            p->at++;
        } else {
            for (;;) {
                skip_space(p);
                if (p->at >= p->end || *p->at != '"') {
                    fail(p, "expected a key");
                    break;
                }
                p->at++;
                char *key = parse_string(p);
                skip_space(p);
                if (p->at >= p->end || *p->at != ':') {
                    free(key);
                    fail(p, "expected ':'");
                    break;
                }
                p->at++;
                sc_json *value = parse_value(p);
                if (!value) {
                    free(key);
                    break;
                }
                reserve(j);
                j->keys[j->count] = key;
                j->items[j->count++] = value;
                skip_space(p);
                if (p->at < p->end && *p->at == ',') {
                    p->at++;
                    continue;
                }
                if (p->at < p->end && *p->at == '}') {
                    p->at++;
                    break;
                }
                fail(p, "expected ',' or '}'");
                break;
            }
        }
    } else if (c == '[') {
        p->at++;
        j = make(SC_JSON_ARRAY);
        skip_space(p);
        if (p->at < p->end && *p->at == ']') {
            p->at++;
        } else {
            for (;;) {
                sc_json *value = parse_value(p);
                if (!value) {
                    break;
                }
                sc_json_append(j, value);
                skip_space(p);
                if (p->at < p->end && *p->at == ',') {
                    p->at++;
                    continue;
                }
                if (p->at < p->end && *p->at == ']') {
                    p->at++;
                    break;
                }
                fail(p, "expected ',' or ']'");
                break;
            }
        }
    } else if (c == '"') {
        p->at++;
        j = make(SC_JSON_STRING);
        j->string = parse_string(p);
    } else if (literal(p, "true")) {
        j = sc_json_bool(true);
    } else if (literal(p, "false")) {
        j = sc_json_bool(false);
    } else if (literal(p, "null")) {
        j = sc_json_null();
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        j = parse_number(p);
    } else {
        fail(p, "unexpected character '%c'", c);
    }
    p->depth--;
    if (p->failed) {
        sc_json_free(j);
        return NULL;
    }
    return j;
}

sc_json *sc_json_parse(const char *text, size_t length, char *error, size_t error_size) {
    parser p = {text, text + length, error, error_size, false, 0};
    sc_json *j = parse_value(&p);
    if (j) {
        skip_space(&p);
        if (p.at != p.end) {
            fail(&p, "trailing text after the document");
            sc_json_free(j);
            j = NULL;
        }
    }
    return j;
}

sc_json *sc_json_read_file(const char *path, char *error, size_t error_size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(error, error_size, "cannot open '%s': %s", path, strerror(errno));
        return NULL;
    }
    text_buffer b = {0};
    char chunk[65536];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) {
        put(&b, chunk, n);
    }
    fclose(f);
    sc_json *j = sc_json_parse(b.data ? b.data : "", b.length, error, error_size);
    free(b.data);
    return j;
}

// MARK: Writing

static void format_shortest(double v, bool single, char *out, size_t size) {
    if (!isfinite(v)) {
        snprintf(out, size, "null");
        return;
    }
    if (v == 0) {
        snprintf(out, size, signbit(v) ? "-0.0" : "0.0");
        return;
    }
    char scientific[40];
    int precision;
    for (precision = 1; precision <= 17; precision++) {
        snprintf(scientific, sizeof scientific, "%.*e", precision - 1, v);
        double back = strtod(scientific, NULL);
        if (single ? (float)back == (float)v : back == v) {
            break;
        }
    }
    // Split "-d.ddde+XX" into its digits and decimal exponent.
    const char *s = scientific;
    bool negative = *s == '-';
    if (negative) {
        s++;
    }
    char digits[32];
    int count = 0;
    for (; *s && *s != 'e'; s++) {
        if (*s >= '0' && *s <= '9') {
            digits[count++] = *s;
        }
    }
    int exponent = *s == 'e' ? atoi(s + 1) : 0;
    while (count > 1 && digits[count - 1] == '0') {
        count--;
    }
    char text[64];
    int at = 0;
    if (negative) {
        text[at++] = '-';
    }
    if (exponent >= -4 && exponent < 16) {
        // Fixed notation, always with a fractional part, like Python's repr.
        if (exponent < 0) {
            text[at++] = '0';
            text[at++] = '.';
            for (int i = 0; i < -exponent - 1; i++) {
                text[at++] = '0';
            }
            for (int i = 0; i < count; i++) {
                text[at++] = digits[i];
            }
        } else {
            for (int i = 0; i <= exponent; i++) {
                text[at++] = i < count ? digits[i] : '0';
            }
            text[at++] = '.';
            if (count > exponent + 1) {
                for (int i = exponent + 1; i < count; i++) {
                    text[at++] = digits[i];
                }
            } else {
                text[at++] = '0';
            }
        }
        text[at] = '\0';
    } else {
        text[at++] = digits[0];
        if (count > 1) {
            text[at++] = '.';
            for (int i = 1; i < count; i++) {
                text[at++] = digits[i];
            }
        }
        snprintf(text + at, sizeof text - (size_t)at, "e%c%02d", exponent < 0 ? '-' : '+', exponent < 0 ? -exponent : exponent);
    }
    snprintf(out, size, "%s", text);
}

void sc_json_format_double(double v, char *out, size_t size) { format_shortest(v, false, out, size); }

void sc_json_format_float(float v, char *out, size_t size) { format_shortest((double)v, true, out, size); }

static void write_string(text_buffer *b, const char *s) {
    put_char(b, '"');
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        switch (*c) {
            case '"':
                put(b, "\\\"", 2);
                break;
            case '\\':
                put(b, "\\\\", 2);
                break;
            case '\b':
                put(b, "\\b", 2);
                break;
            case '\f':
                put(b, "\\f", 2);
                break;
            case '\n':
                put(b, "\\n", 2);
                break;
            case '\r':
                put(b, "\\r", 2);
                break;
            case '\t':
                put(b, "\\t", 2);
                break;
            default:
                if (*c < 0x20) {
                    char escape[8];
                    snprintf(escape, sizeof escape, "\\u%04x", *c);
                    put(b, escape, 6);
                } else {
                    put_char(b, (char)*c);
                }
        }
    }
    put_char(b, '"');
}

/// Insertion sort of key indices: objects are small, and this keeps the writer free of shared state.
static void sort_keys(const sc_json *j, int *order) {
    for (int i = 0; i < j->count; i++) {
        order[i] = i;
    }
    for (int i = 1; i < j->count; i++) {
        int k = order[i], at = i;
        while (at > 0 && strcmp(j->keys[order[at - 1]], j->keys[k]) > 0) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = k;
    }
}

/// Writes a value; indent < 0 is compact, otherwise each element starts a new line indented by that many spaces a level.
static void write_value(text_buffer *b, const sc_json *j, int indent, int depth);

static void newline(text_buffer *b, int indent, int depth) {
    put_char(b, '\n');
    for (int i = 0; i < indent * depth; i++) {
        put_char(b, ' ');
    }
}

static void write_value(text_buffer *b, const sc_json *j, int indent, int depth) {
    char number[64];
    switch (j->type) {
        case SC_JSON_NULL:
            put(b, "null", 4);
            break;
        case SC_JSON_BOOL:
            if (j->boolean) {
                put(b, "true", 4);
            } else {
                put(b, "false", 5);
            }
            break;
        case SC_JSON_NUMBER:
            if (j->is_integer) {
                snprintf(number, sizeof number, "%lld", (long long)j->integer);
            } else if (j->single) {
                sc_json_format_float((float)j->number, number, sizeof number);
            } else {
                sc_json_format_double(j->number, number, sizeof number);
            }
            put(b, number, strlen(number));
            break;
        case SC_JSON_STRING:
            write_string(b, j->string);
            break;
        case SC_JSON_ARRAY:
            put_char(b, '[');
            for (int i = 0; i < j->count; i++) {
                if (i > 0) {
                    put_char(b, ',');
                }
                if (indent >= 0) {
                    newline(b, indent, depth + 1);
                }
                write_value(b, j->items[i], indent, depth + 1);
            }
            if (indent >= 0 && j->count > 0) {
                newline(b, indent, depth);
            }
            put_char(b, ']');
            break;
        case SC_JSON_OBJECT: {
            int *order = malloc(sizeof(int) * (size_t)(j->count > 0 ? j->count : 1));
            sort_keys(j, order);
            put_char(b, '{');
            for (int i = 0; i < j->count; i++) {
                if (i > 0) {
                    put_char(b, ',');
                }
                if (indent >= 0) {
                    newline(b, indent, depth + 1);
                }
                write_string(b, j->keys[order[i]]);
                put_char(b, ':');
                if (indent >= 0) {
                    put_char(b, ' ');
                }
                write_value(b, j->items[order[i]], indent, depth + 1);
            }
            if (indent >= 0 && j->count > 0) {
                newline(b, indent, depth);
            }
            put_char(b, '}');
            free(order);
            break;
        }
    }
}

char *sc_json_write(const sc_json *j) {
    text_buffer b = {0};
    put(&b, "", 0);
    write_value(&b, j, -1, 0);
    return b.data;
}

char *sc_json_write_pretty(const sc_json *j) {
    text_buffer b = {0};
    put(&b, "", 0);
    write_value(&b, j, 2, 0);
    put_char(&b, '\n');
    return b.data;
}

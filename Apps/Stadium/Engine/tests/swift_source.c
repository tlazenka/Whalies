// The Swift the engine ports, read from the app's sources (see swift_source.h).

#include "swift_source.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "stadium/glb.h"

extern const char *stadium_root;

/// A Swift declaration's text: from the first line that starts with `start` to the brace closing it at the same
/// indentation (a signature may run over several lines), or the property's lines up to its closing bracket, or that
/// one line for a one-line function.
char *swift_declaration(const char *relative, const char *start) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", stadium_root, relative);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = malloc((size_t)size + 1);
    size_t got = fread(text, 1, (size_t)size, f);
    fclose(f);
    text[got] = 0;
    // The file's lines, each without its newline.
    int count = 1;
    for (size_t i = 0; i < got; i++) {
        count += text[i] == '\n';
    }
    char **lines = malloc(sizeof(char *) * (size_t)count);
    int n = 0;
    for (char *line = text; line; n++) {
        lines[n] = line;
        line = strchr(line, '\n');
        if (line) {
            *line++ = 0;
        }
    }
    int first = -1, last = -1;
    for (int i = 0; i < n && first < 0; i++) {
        first = strncmp(lines[i], start, strlen(start)) == 0 ? i : -1;
    }
    if (first >= 0) {
        size_t indent = strspn(lines[first], " ");
        const char *body = lines[first] + indent;
        size_t length = strlen(lines[first]);
        char tail = length ? lines[first][length - 1] : 0;
        int open = tail == '{' ? first : -1;
        if (open < 0 && tail != '}' && strncmp(body, "static let", 10) != 0 && strncmp(body, "static var", 10) != 0 &&
            strncmp(body, "let ", 4) != 0 && strncmp(body, "var ", 4) != 0) {
            // A signature over several lines: it ends on the line that opens the body.
            for (int i = first + 1; i < n && open < 0; i++) {
                size_t l = strlen(lines[i]);
                open = l && lines[i][l - 1] == '{' ? i : -1;
            }
        }
        last = first;
        if (open < 0 && tail != '}') {
            // A property: it runs on while its brackets are open (an array literal over several lines).
            int depth = 0;
            for (int i = first; i < n; i++) {
                for (const char *c = lines[i]; *c; c++) {
                    depth += (*c == '(' || *c == '[' || *c == '{') - (*c == ')' || *c == ']' || *c == '}');
                }
                last = i;
                if (depth <= 0) {
                    break;
                }
            }
        }
        for (int i = open + 1; open >= 0 && i < n; i++) {
            if (strlen(lines[i]) == indent + 1 && strspn(lines[i], " ") == indent && lines[i][indent] == '}') {
                last = i;
                break;
            }
        }
    }
    char *out = NULL;
    if (first >= 0) {
        size_t total = 1;
        for (int i = first; i <= last; i++) {
            total += strlen(lines[i]) + 1;
        }
        out = malloc(total);
        out[0] = 0;
        for (int i = first; i <= last; i++) {
            strcat(out, lines[i]);
            strcat(out, "\n");
        }
    }
    free(lines);
    free(text);
    return out;
}

void swift_check_pins(const swift_pin *pins, int count) {
    for (int i = 0; i < count; i++) {
        char *text = swift_declaration(pins[i].file, pins[i].start);
        char hex[65] = "";
        if (text) {
            sc_sha256_hex(text, strlen(text), hex);
        }
        CHECK(text && strcmp(hex, pins[i].sha256) == 0,
              "%s, '%s' is not the Swift the engine ports (sha256 %s): port the change to the engine, then pin the new text", pins[i].file,
              pins[i].start, text ? hex : "(not found)");
        free(text);
    }
}

int swift_occurrences(const char *relative, const char *text) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", stadium_root, relative);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *file = malloc((size_t)size + 1);
    size_t got = fread(file, 1, (size_t)size, f);
    fclose(f);
    file[got] = 0;
    int count = 0;
    for (const char *at = strstr(file, text); at && *text; at = strstr(at + 1, text)) {
        count++;
    }
    free(file);
    return count;
}

void swift_check_values(const swift_value *values, int count) {
    for (int i = 0; i < count; i++) {
        const swift_value *v = &values[i];
        char text[512];
        if (strstr(v->format, "%d")) {
            snprintf(text, sizeof text, v->format, (int)v->values[0], (int)v->values[1], (int)v->values[2], (int)v->values[3], (int)v->values[4],
                     (int)v->values[5]);
        } else {
            snprintf(text, sizeof text, v->format, v->values[0], v->values[1], v->values[2], v->values[3], v->values[4], v->values[5]);
        }
        int n = swift_occurrences(v->file, text);
        CHECK(n == 1, "%s: '%s' is %s: the engine's constant and the Swift's differ; port the Swift's value", v->file, text,
              n < 0 ? "not readable" : n == 0 ? "not in the Swift" : "in the Swift more than once");
    }
}

/// The digest SkinPins.swift pins for a package, as the package audit reads it.
bool swift_package_pin(const char *package, char out[65]) {
    size_t size = 0;
    char path[1024];
    snprintf(path, sizeof path, "%s/Sources/StadiumKit/Skin/SkinPins.swift", stadium_root);
    FILE *f = fopen(path, "rb");
    char text[4096] = {0}, key[64];
    if (f) {
        size = fread(text, 1, sizeof text - 1, f);
        fclose(f);
    }
    snprintf(key, sizeof key, "static let %s = \"", package);
    const char *at = size ? strstr(text, key) : NULL;
    if (!at) {
        return false;
    }
    at += strlen(key);
    for (int i = 0; i < 64; i++) {
        bool hex = (at[i] >= '0' && at[i] <= '9') || (at[i] >= 'a' && at[i] <= 'f');
        if (!hex) {
            return false;
        }
        out[i] = at[i];
    }
    out[64] = 0;
    return at[64] == '"';
}

/// The fractional decimal literals in a span of source, in order, a repeat of the one before counted once (the Swift's
/// SIMD3(repeating: r) is the C's V(r, r, r)): a port that slips or reorders a number no longer reads as the Swift does.
int swift_decimals(const char *text, float *out, int cap) {
    int n = 0;
    for (const char *c = text; *c; c++) {
        bool starts = *c >= '0' && *c <= '9' && (c == text || !((c[-1] >= '0' && c[-1] <= '9') || (c[-1] >= 'a' && c[-1] <= 'z') ||
                                                               (c[-1] >= 'A' && c[-1] <= 'Z') || c[-1] == '_' || c[-1] == '.'));
        if (!starts) {
            continue;
        }
        const char *k = c;
        while (*k >= '0' && *k <= '9') {
            k++;
        }
        if (!(k[0] == '.' && k[1] >= '0' && k[1] <= '9')) {
            c = k - 1;
            continue;
        }
        char *end = NULL;
        double v = strtod(c, &end);
        // Whole numbers say nothing about the artwork: the C writes 0 and 1 where the Swift writes .zero and Float(1).
        if (v != floor(v) && !(n > 0 && out[n - 1] == (float)v) && n < cap) {
            out[n++] = (float)v;
        }
        c = end - 1;
    }
    return n;
}

void swift_literal_parity(const literal_pair *pairs, int count) {
    for (int i = 0; i < count; i++) {
        char *swift = swift_declaration(pairs[i].swift, pairs[i].swift_start);
        char *port = swift_declaration(pairs[i].port, pairs[i].port_start);
        float a[200], b[200];
        int na = swift ? swift_decimals(swift, a, 200) : -1, nb = port ? swift_decimals(port, b, 200) : -2, first = -1;
        for (int x = 0; x < na && x < nb && first < 0; x++) {
            first = a[x] != b[x] ? x : -1;
        }
        CHECK(swift && port && na == nb && first < 0, "%s: the port's decimal literals are the Swift's, in order (%d and %d, first apart at %d)",
              pairs[i].port_start, na, nb, first);
        free(swift);
        free(port);
    }
}

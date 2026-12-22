// The skin contract (milestone 4a): StadiumKit's SkinTests and the skin expectations of RevisionThreeReleaseTests,
// ported under their names; every reason the validator gives, with the Swift's wording; strict JSON; the Swift's own
// tables read from its text; and pins on the declarations the port follows.
//
//   skin-roles      the roles, services, poses, anchors, signals, generators and reasons, against the Swift's text
//   skin-recipes    recipes, figure builds and looks, face sheets, against the Swift's text and at their bounds
//   skin-json       strict JSON and confined paths, in memory and on disk
//   skin-validator  SkinTests and the release tests' catalog check; each reason and its description
//   skin-library    the pins, staging, the fallback to Field, and the variants the 3b cast picks

#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#endif

#include <math.h>
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "check.h"
#include "stadium/cast.h"
#include "stadium/glb.h"
#include "stadium/skin.h"
#include "swift_source.h"

extern const char *stadium_root, *scratch_root;
const sc_cast_package *test_cast_package(int which);

#define ROLE_FILE "Sources/StadiumKit/Skin/SkinRole.swift"
#define RECIPE_FILE "Sources/StadiumKit/Skin/SkinRecipe.swift"
#define PACKAGE_FILE "Sources/StadiumKit/Skin/SkinPackage.swift"
#define VALIDATOR_FILE "Sources/StadiumKit/Skin/SkinValidator.swift"
#define LIBRARY_FILE "Sources/StadiumKit/Skin/SkinLibrary.swift"
#define BUILD_FILE "Sources/StadiumKit/Figures/FigureBuild.swift"
#define PORT_FILE "Engine/assets/src/skin.c"

static const char *in(const char *a, const char *b) {
    static char paths[4][1024];
    static int next = 0;
    char *p = paths[next++ % 4];
    snprintf(p, sizeof paths[0], "%s/%s", a, b);
    return p;
}

static const char *skins(void) { return in(stadium_root, "Sources/StadiumKit/Resources/Skins"); }

// MARK: JSON helpers for building defective packages

static sc_json *get(sc_json *o, const char *key) { return (sc_json *)sc_json_get(o, key); }

static void json_remove(sc_json *o, const char *key) {
    for (int i = 0; o && i < o->count; i++) {
        if (strcmp(o->keys[i], key) == 0) {
            sc_json_free(o->items[i]);
            free(o->keys[i]);
            memmove(&o->items[i], &o->items[i + 1], sizeof(sc_json *) * (size_t)(o->count - i - 1));
            memmove(&o->keys[i], &o->keys[i + 1], sizeof(char *) * (size_t)(o->count - i - 1));
            o->count--;
            return;
        }
    }
}

static sc_json *json_clone(const sc_json *j) {
    char *text = sc_json_write(j);
    sc_json *copy = sc_json_parse(text, strlen(text), NULL, 0);
    free(text);
    return copy;
}

static sc_json *strings(int count, const char *const *items) {
    sc_json *a = sc_json_array();
    for (int i = 0; i < count; i++) {
        sc_json_append(a, sc_json_string(items[i]));
    }
    return a;
}

// MARK: PackageCopy: a bundled package copied into memory

typedef struct pkg {
    sc_skin_source files;
    char catalog[128];
} pkg;

static bool pkg_copy(const char *id, pkg *out) {
    memset(out, 0, sizeof *out);
    sc_skin_source dir;
    if (!sc_skin_bundled(skins(), id, &dir)) {
        return false;
    }
    sc_skin_memory(&out->files, "copy");
    size_t n;
    unsigned char *bytes = sc_skin_source_read(&dir, "manifest.json", &n);
    sc_json *manifest = bytes ? sc_skin_json_parse(bytes, n, NULL, 0) : NULL;
    const sc_json *catalog_id = manifest ? sc_json_get(manifest, "catalog") : NULL;
    bool ok = catalog_id && catalog_id->type == SC_JSON_STRING;
    if (ok) {
        sc_skin_memory_put(&out->files, "manifest.json", bytes, n);
        snprintf(out->catalog, sizeof out->catalog, "%s.json", catalog_id->string);
    }
    free(bytes);
    sc_json_free(manifest);
    bytes = ok ? sc_skin_source_read(&dir, out->catalog, &n) : NULL;
    sc_json *catalog = bytes ? sc_skin_json_parse(bytes, n, NULL, 0) : NULL;
    const sc_json *resources = catalog ? sc_json_get(catalog, "resources") : NULL;
    ok = resources && resources->type == SC_JSON_ARRAY;
    if (ok) {
        sc_skin_memory_put(&out->files, out->catalog, bytes, n);
    }
    free(bytes);
    for (int i = 0; ok && i < resources->count; i++) {
        const sc_json *path = sc_json_get(resources->items[i], "path");
        unsigned char *file = path ? sc_skin_source_read(&dir, path->string, &n) : NULL;
        ok = file != NULL;
        if (ok) {
            sc_skin_memory_put(&out->files, path->string, file, n);
        }
        free(file);
    }
    sc_json_free(catalog);
    sc_skin_source_free(&dir);
    return ok;
}

static void pkg_free(pkg *p) { sc_skin_source_free(&p->files); }

static pkg pkg_clone(const pkg *p) {
    pkg out;
    sc_skin_source_copy(&out.files, &p->files);
    memcpy(out.catalog, p->catalog, sizeof out.catalog);
    return out;
}

static sc_json *pkg_json(const pkg *p, const char *path) {
    size_t n;
    unsigned char *bytes = sc_skin_source_read(&p->files, path, &n);
    sc_json *j = bytes ? sc_skin_json_parse(bytes, n, NULL, 0) : NULL;
    free(bytes);
    return j;
}

/// Writes a document as JSONValue.text does: compact, keys sorted.
static void pkg_write(pkg *p, const char *path, const sc_json *v) {
    char *text = sc_json_write(v);
    sc_skin_memory_put(&p->files, path, (const unsigned char *)text, strlen(text));
    free(text);
}

static void pkg_put_text(pkg *p, const char *path, const char *text) {
    sc_skin_memory_put(&p->files, path, (const unsigned char *)text, strlen(text));
}

/// The path a resource has in the catalog (static storage), or NULL.
static const char *pkg_path_of(const pkg *p, const char *resource) {
    static char path[256];
    sc_json *catalog = pkg_json(p, p->catalog);
    const sc_json *resources = catalog ? sc_json_get(catalog, "resources") : NULL;
    const char *found = NULL;
    for (int i = 0; resources && i < resources->count; i++) {
        const sc_json *id = sc_json_get(resources->items[i], "id"), *where = sc_json_get(resources->items[i], "path");
        if (id && id->type == SC_JSON_STRING && strcmp(id->string, resource) == 0 && where && where->type == SC_JSON_STRING) {
            snprintf(path, sizeof path, "%s", where->string);
            found = path;
            break;
        }
    }
    sc_json_free(catalog);
    return found;
}

typedef void (*json_edit)(sc_json *target, void *context);

static void pkg_edit_manifest(pkg *p, json_edit change, void *context) {
    sc_json *m = pkg_json(p, "manifest.json");
    change(m, context);
    pkg_write(p, "manifest.json", m);
    sc_json_free(m);
}

static void pkg_edit_roles(pkg *p, json_edit change, void *context) {
    sc_json *m = pkg_json(p, "manifest.json");
    change(get(m, "roles"), context);
    pkg_write(p, "manifest.json", m);
    sc_json_free(m);
}

static void pkg_edit_catalog(pkg *p, json_edit change, void *context) {
    sc_json *c = pkg_json(p, p->catalog);
    change(get(c, "resources"), context);
    pkg_write(p, p->catalog, c);
    sc_json_free(c);
}

/// Replaces a resource's bytes and records their digest, so only the intended defect remains.
static void pkg_replace(pkg *p, const char *resource, const unsigned char *bytes, size_t size) {
    const char *path = pkg_path_of(p, resource);
    if (!path) {
        return;
    }
    sc_skin_memory_put(&p->files, path, bytes, size);
    char digest[65];
    sc_sha256_hex(bytes, size, digest);
    sc_json *c = pkg_json(p, p->catalog);
    sc_json *resources = get(c, "resources");
    for (int i = 0; resources && i < resources->count; i++) {
        const sc_json *id = sc_json_get(resources->items[i], "id");
        if (id && strcmp(id->string, resource) == 0) {
            sc_json_set(resources->items[i], "sha256", sc_json_string(digest));
        }
    }
    pkg_write(p, p->catalog, c);
    sc_json_free(c);
}

static void pkg_edit_recipe(pkg *p, const char *resource, json_edit change, void *context) {
    const char *path = pkg_path_of(p, resource);
    sc_json *recipe = path ? pkg_json(p, path) : NULL;
    if (!recipe) {
        return;
    }
    if (!sc_json_get(recipe, "parameters")) {
        sc_json_set(recipe, "parameters", sc_json_object());
    }
    change(get(recipe, "parameters"), context);
    char *text = sc_json_write(recipe);
    pkg_replace(p, resource, (const unsigned char *)text, strlen(text));
    free(text);
    sc_json_free(recipe);
}

/// The catalog entry with an id, for changing in place.
static sc_json *entry_with(sc_json *resources, const char *id) {
    for (int i = 0; resources && i < resources->count; i++) {
        const sc_json *e = sc_json_get(resources->items[i], "id");
        if (e && e->type == SC_JSON_STRING && strcmp(e->string, id) == 0) {
            return resources->items[i];
        }
    }
    return NULL;
}

/// Validates and frees: whether it was rejected, and whether any issue had the reason (and the text, if given).
static bool rejected_with(const sc_skin_source *s, sc_skin_reason reason, const char *text, char *description, size_t size) {
    sc_skin_rejection r;
    sc_skin *skin = sc_skin_validate(s, &sc_skin_budget_phone, &r);
    bool found = false;
    for (int i = 0; i < r.count && !found; i++) {
        found = r.issues[i].reason == reason && (!text || (r.issues[i].text && strcmp(r.issues[i].text, text) == 0));
    }
    if (description) {
        char *d = skin ? NULL : sc_skin_rejection_describe(&r);
        snprintf(description, size, "%s", d ? d : "accepted");
        free(d);
    }
    sc_skin_free(skin);
    sc_skin_rejection_free(&r);
    return !skin && found;
}

static bool validates(const sc_skin_source *s) {
    sc_skin_rejection r;
    sc_skin *skin = sc_skin_validate(s, &sc_skin_budget_phone, &r);
    if (!skin) {
        char *d = sc_skin_rejection_describe(&r);
        fprintf(stderr, "  (rejected: %.600s)\n", d);
        free(d);
    }
    sc_skin_rejection_free(&r);
    bool ok = skin != NULL;
    sc_skin_free(skin);
    return ok;
}

// MARK: The Swift's tables, read from its text

/// The enum's cases in order, from its declaration: `case a, b` lines at the enum's own indentation (or a one-line
/// enum's `{ case a, b }`), each with its raw value (the case's name unless it is given).
static int swift_cases(const char *file, const char *start, char names[][40], char raws[][40], int cap) {
    char *text = swift_declaration(file, start);
    int n = 0;
    for (char *line = text; line && *line && n < cap;) {
        char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        char buf[1024];
        snprintf(buf, sizeof buf, "%.*s", (int)len, line);
        const char *at = NULL;
        if (strncmp(buf, "    case ", 9) == 0 && buf[9] != '.') {
            at = buf + 9;
        } else if (line == text && strstr(buf, "{ case ")) {
            at = strstr(buf, "{ case ") + 7;
        }
        while (at && *at && n < cap) {
            while (*at == ' ' || *at == ',') {
                at++;
            }
            if (!((*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z'))) {
                break;
            }
            int k = 0;
            while (((*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z') || (*at >= '0' && *at <= '9')) && k < 39) {
                names[n][k++] = *at++;
            }
            names[n][k] = 0;
            snprintf(raws[n], 40, "%s", names[n]);
            if (strncmp(at, " = \"", 4) == 0) {
                at += 4;
                k = 0;
                while (*at && *at != '"' && k < 39) {
                    raws[n][k++] = *at++;
                }
                raws[n][k] = 0;
                at += *at == '"';
            }
            // Associated values: skip to the closing parenthesis.
            if (*at == '(') {
                at = strchr(at, ')');
                at = at ? at + 1 : NULL;
            }
            n++;
            if (!at || *at != ',') {
                break;
            }
        }
        line = end ? end + 1 : NULL;
    }
    free(text);
    return n;
}

/// The strings of a Swift array literal on one line after `marker` (["a", "b"]), into out.
static int swift_string_list(const char *line, const char *marker, char out[][40], int cap) {
    const char *at = strstr(line, marker);
    int n = 0;
    if (!at) {
        return -1;
    }
    at = strchr(at, '[');
    const char *close = at ? strchr(at, ']') : NULL;
    while (at && close && at < close && n < cap) {
        const char *q = strchr(at, '"');
        if (!q || q > close) {
            break;
        }
        const char *e = strchr(q + 1, '"');
        snprintf(out[n++], 40, "%.*s", (int)(e - q - 1), q + 1);
        at = e + 1;
    }
    return n;
}

/// The line of a declaration's text that starts with `start` (after its indentation), into buf.
static bool swift_line(const char *text, const char *start, char *buf, size_t size) {
    for (const char *line = text; line && *line;) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        const char *body = line + strspn(line, " ");
        if (strncmp(body, start, strlen(start)) == 0) {
            snprintf(buf, size, "%.*s", (int)(len - (size_t)(body - line)), body);
            return true;
        }
        line = end ? end + 1 : NULL;
    }
    return false;
}

/// SkinRole's case names and raw values, read from the Swift.
static int role_cases(char names[][40], char raws[][40]) { return swift_cases(ROLE_FILE, "enum SkinRole:", names, raws, 80); }

/// A Swift role case name (displayPortrait) as the port's role, or -1.
static int role_of_case(const char *name) {
    static char names[80][40], raws[80][40];
    static int n = -1;
    if (n < 0) {
        n = role_cases(names, raws);
    }
    for (int i = 0; i < n; i++) {
        if (strcmp(names[i], name) == 0) {
            return sc_skin_role_named(raws[i]);
        }
    }
    return -1;
}

/// Evaluates one of SkinGenerator.fills' case bodies for a role: `false`, `role.isActor`, `role == .x` and
/// `role.prefix == "p"` terms joined by ||. -1 for a term it does not know.
static int swift_fills(const char *body, sc_skin_role role) {
    char copy_[512];
    snprintf(copy_, sizeof copy_, "%s", body);
    int result = 0;
    for (char *term = strtok(copy_, "|"); term; term = strtok(NULL, "|")) {
        while (*term == ' ') {
            term++;
        }
        size_t len = strlen(term);
        while (len && term[len - 1] == ' ') {
            term[--len] = 0;
        }
        if (strcmp(term, "false") == 0) {
            continue;
        } else if (strcmp(term, "role.isActor") == 0) {
            result |= sc_skin_role_is_actor(role);
        } else if (strncmp(term, "role == .", 9) == 0) {
            int r = role_of_case(term + 9);
            if (r < 0) {
                return -1;
            }
            result |= r == (int)role;
        } else if (strncmp(term, "role.prefix == \"", 16) == 0) {
            char prefix[40];
            snprintf(prefix, sizeof prefix, "%.*s", (int)strcspn(term + 16, "\""), term + 16);
            result |= strcmp(sc_skin_role_prefix(role), prefix) == 0;
        } else {
            return -1;
        }
    }
    return result;
}

// MARK: skin-roles

static void check_roles(void) {
    char names[80][40], raws[80][40];
    int n = role_cases(names, raws);
    bool same = n == SC_SKIN_ROLES;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(raws[i], sc_skin_role_names[i]) == 0;
    }
    CHECK(same, "SkinRole's %d cases, in their order, are the port's %d roles", n, SC_SKIN_ROLES);
    for (int r = 0; r < SC_SKIN_ROLES; r++) {
        const char *name = sc_skin_role_names[r];
        CHECK(sc_skin_role_named(name) == r, "%s names its role", name);
        CHECK(strlen(sc_skin_role_prefix((sc_skin_role)r)) == strcspn(name, ".") &&
                  strncmp(name, sc_skin_role_prefix((sc_skin_role)r), strcspn(name, ".")) == 0,
              "%s's prefix is %s", name, sc_skin_role_prefix((sc_skin_role)r));
        bool actor = strncmp(name, "spectator.", 10) == 0 || strncmp(name, "field.", 6) == 0;
        CHECK(sc_skin_role_is_actor((sc_skin_role)r) == actor, "%s is %san actor", name, actor ? "" : "not ");
    }
    CHECK(sc_skin_role_named("venue") < 0 && sc_skin_role_named("venue.shell ") < 0 && sc_skin_role_named(NULL) < 0,
          "only a role's exact key names it");

    // SkinRole.spectators and .fieldRoles, read from the Swift.
    char *role_text = swift_declaration(ROLE_FILE, "enum SkinRole:");
    char line[1024];
    // The lists name cases (.spectatorChild), not strings: compare them by name.
    bool lists_ok = true;
    const struct {
        const char *start;
        const sc_skin_role *roles;
        int count;
    } lists[] = {{"static let spectators", sc_skin_spectator_roles, 4}, {"static let fieldRoles", sc_skin_field_roles, 7}};
    for (int l = 0; l < 2; l++) {
        lists_ok = swift_line(role_text, lists[l].start, line, sizeof line);
        const char *at = strchr(line, '[');
        int k = 0;
        while (lists_ok && at && (at = strchr(at, '.')) && k < 16) {
            char name[40];
            int len = 0;
            at++;
            while ((*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z')) {
                if (len < 39) {
                    name[len++] = *at;
                }
                at++;
            }
            name[len] = 0;
            lists_ok = k < lists[l].count && role_of_case(name) == (int)lists[l].roles[k];
            k++;
        }
        CHECK(lists_ok && k == lists[l].count, "SkinRole's %s are the port's, in order", lists[l].start + 11);
    }
    free(role_text);

    // SkinService: raw values in order, and the one role each fills.
    char services[8][40], service_raws[8][40];
    n = swift_cases(ROLE_FILE, "enum SkinService:", services, service_raws, 8);
    same = n == SC_SKIN_SERVICES;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(service_raws[i], sc_skin_service_names[i]) == 0 && sc_skin_service_named(service_raws[i]) == i;
    }
    CHECK(same, "SkinService's %d cases are the port's services, in order", n);
    char *service_text = swift_declaration(ROLE_FILE, "enum SkinService:");
    for (int s = 0; s < SC_SKIN_SERVICES; s++) {
        char key[128];
        snprintf(key, sizeof key, "case .%.39s: [.", services[s]);
        bool found = swift_line(service_text, key, line, sizeof line);
        int filled = -1;
        // The name runs to the closing bracket.
        char name[40] = {0};
        if (found) {
            snprintf(name, sizeof name, "%.*s", (int)strcspn(strstr(line, "[.") + 2, "]"), strstr(line, "[.") + 2);
            filled = role_of_case(name);
        }
        int fills = 0;
        for (int r = 0; r < SC_SKIN_ROLES; r++) {
            fills += sc_skin_service_fills((sc_skin_service)s, (sc_skin_role)r);
        }
        CHECK(found && filled >= 0 && sc_skin_service_fills((sc_skin_service)s, (sc_skin_role)filled) && fills == 1,
              "%s fills %s alone, as SkinService.roles has it", sc_skin_service_names[s], name);
    }
    free(service_text);

    // FigurePoseKind, FigureAnchorKind and FaceSignal: the names in order, and the lists each kind of person uses.
    char kinds[16][40], kind_raws[16][40];
    n = swift_cases(ROLE_FILE, "enum FigurePoseKind:", kinds, kind_raws, 16);
    same = n == 8;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(kind_raws[i], sc_skin_pose_names[i]) == 0;
    }
    CHECK(same, "FigurePoseKind's %d cases are fc_pose's, in order", n);
    n = swift_cases(ROLE_FILE, "enum FigureAnchorKind:", kinds, kind_raws, 16);
    same = n == SC_SKIN_ANCHORS;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(kind_raws[i], sc_skin_anchor_names[i]) == 0;
    }
    CHECK(same, "FigureAnchorKind's %d cases are the port's anchors, in order", n);
    n = swift_cases(ROLE_FILE, "enum FaceSignal:", kinds, kind_raws, 16);
    same = n == 6;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(kind_raws[i], sc_skin_signal_names[i]) == 0;
    }
    CHECK(same, "FaceSignal's %d cases are fc_signal's, in order", n);
    const struct {
        const char *decl, *start;
        const char *const *names;
        const int *kinds;
        int count;
    } kind_lists[] = {
        {"enum FigurePoseKind:", "static let spectator", sc_skin_pose_names, (const int *)sc_skin_spectator_poses, 5},
        {"enum FigurePoseKind:", "static let field", sc_skin_pose_names, (const int *)sc_skin_field_poses, 3},
        {"enum FigureAnchorKind:", "static let field", sc_skin_anchor_names, (const int *)sc_skin_field_anchors, 9},
    };
    for (int l = 0; l < 3; l++) {
        char *text = swift_declaration(ROLE_FILE, kind_lists[l].decl);
        bool found = swift_line(text, kind_lists[l].start, line, sizeof line);
        const char *at = found ? strchr(line, '[') : NULL;
        int k = 0;
        bool ok = at != NULL;
        while (ok && (at = strchr(at, '.'))) {
            char name[40];
            int len = 0;
            at++;
            while ((*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z')) {
                if (len < 39) {
                    name[len++] = *at;
                }
                at++;
            }
            name[len] = 0;
            ok = k < kind_lists[l].count && strcmp(kind_lists[l].names[kind_lists[l].kinds[k]], name) == 0;
            k++;
        }
        CHECK(ok && k == kind_lists[l].count, "%s's %s list is the port's, in order", kind_lists[l].decl + 5, kind_lists[l].start + 11);
        free(text);
    }
    char *anchor_text = swift_declaration(ROLE_FILE, "enum FigureAnchorKind:");
    CHECK(swift_line(anchor_text, "static let spectator: [FigureAnchorKind] = FigureAnchorKind.allCases", line, sizeof line),
          "a spectator publishes every anchor");
    for (int i = 0; i < SC_SKIN_ANCHORS; i++) {
        CHECK(sc_skin_spectator_anchors[i] == (sc_skin_anchor)i, "the spectator's anchors are every anchor, in order");
    }
    free(anchor_text);

    // SkinStyle, SkinGenerator and SkinIssue.Reason.
    n = swift_cases(RECIPE_FILE, "enum SkinStyle:", kinds, kind_raws, 16);
    CHECK(n == SC_SKIN_STYLES && strcmp(kind_raws[0], sc_skin_style_names[SC_STYLE_ROUNDED]) == 0 &&
              strcmp(kind_raws[1], sc_skin_style_names[SC_STYLE_STACKED]) == 0,
          "SkinStyle's cases are rounded and stacked, in order");
    char generators[20][40], generator_raws[20][40];
    n = swift_cases(RECIPE_FILE, "enum SkinGenerator:", generators, generator_raws, 20);
    same = n == SC_SKIN_GENERATORS;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(generator_raws[i], sc_skin_generator_names[i]) == 0;
    }
    CHECK(same, "SkinGenerator's %d cases are the port's generators, in order", n);
    char reasons[24][40], reason_raws[24][40];
    n = swift_cases(VALIDATOR_FILE, "    enum Reason:", reasons, reason_raws, 24);
    // The nested enum sits one level deeper: read its cases at eight spaces.
    if (n == 0) {
        char *text = swift_declaration(VALIDATOR_FILE, "    enum Reason:");
        for (char *l = text; l && *l;) {
            char *e = strchr(l, '\n');
            if (strncmp(l, "        case ", 13) == 0 && n < 24) {
                snprintf(reasons[n], 40, "%.*s", (int)strcspn(l + 13, "(\n"), l + 13);
                n++;
            }
            l = e ? e + 1 : NULL;
        }
        free(text);
    }
    same = n == SC_SKIN_REASONS;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(reasons[i], sc_skin_reason_names[i]) == 0;
    }
    CHECK(same, "SkinIssue.Reason's %d cases are the port's reasons, in order", n);

    // SkinGenerator.fills, required and allowed, evaluated from the Swift's own switches for every generator and role.
    char *generator_text = swift_declaration(RECIPE_FILE, "enum SkinGenerator:");
    const char *blocks[] = {"func fills(", "var required:", "var allowed:"};
    for (int b = 0; b < 3; b++) {
        const char *block = generator_text ? strstr(generator_text, blocks[b]) : NULL;
        int covered = 0;
        bool block_ok = block != NULL;
        for (int g = 0; block_ok && g < SC_SKIN_GENERATORS; g++) {
            // The case line that lists this generator (case .a, .b: ...).
            const char *found = NULL;
            for (const char *l = block; l && *l && !found;) {
                const char *e = strchr(l, '\n');
                char buf[512];
                snprintf(buf, sizeof buf, "%.*s", (int)(e ? e - l : (long)strlen(l)), l);
                const char *body = buf + strspn(buf, " ");
                if (strncmp(body, "case .", 6) == 0) {
                    char key[48];
                    snprintf(key, sizeof key, ".%s", sc_skin_generator_names[g]);
                    const char *colon = strchr(body, ':');
                    for (const char *at = strstr(body, key); at && colon && at < colon; at = strstr(at + 1, key)) {
                        char next = at[strlen(key)];
                        if (next == ',' || next == ':') {
                            found = l;
                            break;
                        }
                    }
                }
                if (strncmp(body, "}", 1) == 0 && strlen(body) == 1) {
                    break;
                }
                l = e ? e + 1 : NULL;
            }
            if (!found) {
                block_ok = false;
                break;
            }
            char buf[512];
            const char *e = strchr(found, '\n');
            snprintf(buf, sizeof buf, "%.*s", (int)(e ? e - found : (long)strlen(found)), found);
            const char *body = strchr(buf, ':') + 1;
            if (b == 0) {
                for (int r = 0; r < SC_SKIN_ROLES && block_ok; r++) {
                    int swift = swift_fills(body, (sc_skin_role)r);
                    block_ok = swift >= 0 && swift == (int)sc_skin_generator_fills((sc_skin_generator)g, (sc_skin_role)r);
                    if (!block_ok) {
                        fprintf(stderr, "  fills(%s, %s): Swift %d\n", sc_skin_generator_names[g], sc_skin_role_names[r], swift);
                    }
                }
            } else {
                char keys[16][40];
                int k = swift_string_list(buf, ":", keys, 16);
                const char *const *port = b == 1 ? sc_skin_generator_required((sc_skin_generator)g) : sc_skin_generator_allowed((sc_skin_generator)g);
                int pn = 0;
                while (port[pn]) {
                    pn++;
                }
                block_ok = k == pn;
                for (int i = 0; block_ok && i < k; i++) {
                    block_ok = strcmp(keys[i], port[i]) == 0;
                }
            }
            covered++;
        }
        CHECK(block_ok && covered == SC_SKIN_GENERATORS, "SkinGenerator.%s, read from the Swift, is the port's for all %d generators",
              blocks[b], SC_SKIN_GENERATORS);
    }
    free(generator_text);
    int filled_by[SC_SKIN_ROLES] = {0};
    for (int g = 0; g < SC_SKIN_GENERATORS; g++) {
        for (int r = 0; r < SC_SKIN_ROLES; r++) {
            filled_by[r] += sc_skin_generator_fills((sc_skin_generator)g, (sc_skin_role)r);
        }
    }
    int unfilled = 0;
    for (int r = 0; r < SC_SKIN_ROLES; r++) {
        unfilled += filled_by[r] == 0;
    }
    // Only the native game and the phone are services alone; the lens is a service an effect recipe could fill too.
    CHECK(unfilled == 2 && filled_by[SC_SKIN_ROLE_DISPLAY_NATIVE_GAME] == 0 && filled_by[SC_SKIN_ROLE_DISPLAY_PHONE] == 0 &&
              filled_by[SC_SKIN_ROLE_EFFECT_LENS] == 1,
          "every role but the native game and the phone has a generator to fill it (%d without)", unfilled);
}

// MARK: skin-recipes

static sc_json *doc_of(const char *json) { return sc_skin_json_parse((const unsigned char *)json, strlen(json), NULL, 0); }

/// The recipe a one-recipe package resolves to, or the first issue's description: SkinRecipe.parse seen through the
/// validator, which is how the app reads every recipe.
static void recipe_issue(const char *recipe_json, sc_skin_reason *reason, char *text, size_t size) {
    sc_skin_source s;
    sc_skin_memory(&s, "one");
    char digest[65];
    sc_sha256_hex(recipe_json, strlen(recipe_json), digest);
    char manifest[256], catalog[512];
    snprintf(manifest, sizeof manifest, "{\"schema\": 1, \"id\": \"one\", \"revision\": 1, \"catalog\": \"one-resources\", \"roles\": {}}");
    snprintf(catalog, sizeof catalog,
             "{\"schema\": 1, \"id\": \"one-resources\", \"resources\": [{\"id\": \"r\", \"kind\": \"recipe\", \"path\": \"r.json\", "
             "\"sha256\": \"%s\", \"provenance\": \"CB-TEST\"}]}",
             digest);
    sc_skin_memory_put(&s, "manifest.json", (const unsigned char *)manifest, strlen(manifest));
    sc_skin_memory_put(&s, "one-resources.json", (const unsigned char *)catalog, strlen(catalog));
    sc_skin_memory_put(&s, "r.json", (const unsigned char *)recipe_json, strlen(recipe_json));
    sc_skin_rejection r;
    sc_skin *skin = sc_skin_validate(&s, &sc_skin_budget_phone, &r);
    *reason = SC_SKIN_REASONS;
    text[0] = 0;
    // The first issue about the recipe itself (the roles are all missing: those come after).
    for (int i = 0; i < r.count; i++) {
        if (r.issues[i].resource && strcmp(r.issues[i].resource, "r") == 0) {
            *reason = r.issues[i].reason;
            sc_skin_issue_describe(&r.issues[i], text, size);
            break;
        }
    }
    sc_skin_free(skin);
    sc_skin_rejection_free(&r);
    sc_skin_source_free(&s);
}

static void check_recipe_parse(void) {
    const struct {
        const char *recipe;
        sc_skin_reason reason;
        const char *description;
    } cases[] = {
        {"[]", SC_SKIN_UNSUPPORTED_RESOURCE, "one r1 [r]: unsupportedResource(\"a recipe must be an object\")"},
        {"{\"generator\": \"prop\", \"style\": \"rounded\", \"parameters\": {}, \"zeta\": 1, \"alpha\": 2}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"unknown recipe keys [\\\"alpha\\\", \\\"zeta\\\"]\")"},
        {"{\"style\": \"rounded\", \"parameters\": {}}", SC_SKIN_UNSUPPORTED_RESOURCE, "one r1 [r]: unsupportedResource(\"unknown generator none\")"},
        {"{\"generator\": 3, \"style\": \"rounded\", \"parameters\": {}}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"unknown generator none\")"},
        {"{\"generator\": \"script\", \"style\": \"rounded\", \"parameters\": {}}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"unknown generator script\")"},
        {"{\"generator\": \"prop\", \"style\": \"flat\", \"parameters\": {}}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"unknown style flat\")"},
        {"{\"generator\": \"script\", \"style\": \"flat\"}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"unknown generator script\")"},
        {"{\"zeta\": 1}", SC_SKIN_UNSUPPORTED_RESOURCE, "one r1 [r]: unsupportedResource(\"unknown recipe keys [\\\"zeta\\\"]\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\"}", SC_SKIN_UNSUPPORTED_RESOURCE, "one r1 [r]: unsupportedResource(\"missing parameters\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": []}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"missing parameters\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": {\"colors\": {}}}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"prop recipe without part\")"},
        {"{\"generator\": \"team\", \"style\": \"stacked\", \"parameters\": {\"side\": \"home\", \"colors\": {}}}", SC_SKIN_UNSUPPORTED_RESOURCE,
         "one r1 [r]: unsupportedResource(\"team recipe without pattern\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": {\"part\": \"bun\", \"colors\": {}, \"size\": 1, \"zz\": 1, \"aa\": 2}}",
         SC_SKIN_UNSUPPORTED_RESOURCE, "one r1 [r]: unsupportedResource(\"unknown prop parameters [\\\"aa\\\", \\\"zz\\\"]\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": {\"part\": \"bun\", \"colors\": {\"b\": [0, 0, 2], \"a\": [1, 1]}}}",
         SC_SKIN_OUT_OF_BOUNDS, "one r1 [r]: outOfBounds(\"colour a is not three channels in 0...1\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": {\"part\": \"bun\", \"colors\": {\"a\": [0, 0.5, \"1\"]}}}",
         SC_SKIN_OUT_OF_BOUNDS, "one r1 [r]: outOfBounds(\"colour a is not three channels in 0...1\")"},
        {"{\"generator\": \"prop\", \"style\": \"stacked\", \"parameters\": {\"part\": \"bun\", \"colors\": {\"a\": [-0.0, 1, 0.25]}}}",
         SC_SKIN_REASONS, ""},
        {"{\"generator\": \"palette\", \"style\": \"rounded\", \"parameters\": {\"colors\": {}}}", SC_SKIN_REASONS, ""},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        sc_skin_reason reason;
        char text[512];
        recipe_issue(cases[i].recipe, &reason, text, sizeof text);
        CHECK(reason == cases[i].reason && strcmp(text, cases[i].description) == 0, "SkinRecipe.parse(%s): %s, not %s", cases[i].recipe, text,
              cases[i].description);
    }

    // Every generator's first required key, missing.
    for (int g = 0; g < SC_SKIN_GENERATORS; g++) {
        const char *const *required = sc_skin_generator_required((sc_skin_generator)g);
        char recipe[256], expected[256], text[512];
        snprintf(recipe, sizeof recipe, "{\"generator\": \"%s\", \"style\": \"rounded\", \"parameters\": {}}", sc_skin_generator_names[g]);
        snprintf(expected, sizeof expected, "one r1 [r]: unsupportedResource(\"%s recipe without %s\")", sc_skin_generator_names[g], required[0]);
        sc_skin_reason reason;
        recipe_issue(recipe, &reason, text, sizeof text);
        CHECK(strcmp(text, expected) == 0, "a %s recipe needs %s: %s", sc_skin_generator_names[g], required[0], text);
    }

    // The accessors, with their fallbacks.
    sc_json *doc = doc_of("{\"n\": 0.25, \"big\": 1e300, \"s\": \"text\", \"o\": {\"x\": 1}, \"colors\": {\"bun\": [1, 0.5, 0], "
                          "\"bad\": [1, 2, 3]}, \"list\": [1]}");
    sc_skin_recipe r = {SC_SKIN_GENERATOR_PROP, SC_STYLE_ROUNDED, doc};
    CHECK(sc_skin_recipe_number(&r, "n", 9) == 0.25f && sc_skin_recipe_number(&r, "s", 9) == 9 && sc_skin_recipe_number(&r, "none", 7) == 7,
          "number: a number, else the fallback");
    CHECK(isinf(sc_skin_recipe_number(&r, "big", 9)), "number: a Double past Float's range becomes infinite, as Float(n) does");
    CHECK(strcmp(sc_skin_recipe_string(&r, "s", "f"), "text") == 0 && strcmp(sc_skin_recipe_string(&r, "n", "f"), "f") == 0,
          "string: a string, else the fallback");
    CHECK(sc_skin_recipe_object(&r, "o") && !sc_skin_recipe_object(&r, "list") && !sc_skin_recipe_object(&r, "none"),
          "object: an object, else none (the Swift's empty dictionary)");
    sc_paint grey = sc_paint_make(0.5, 0.5, 0.5);
    sc_paint bun = sc_skin_recipe_color(&r, "bun", grey), bad = sc_skin_recipe_color(&r, "bad", grey), none = sc_skin_recipe_color(&r, "x", grey);
    CHECK(sc_paint_equal(bun, sc_paint_make(1, 0.5, 0)) && sc_paint_equal(bad, grey) && sc_paint_equal(none, grey),
          "color: a valid colour from colors, else the fallback");
    sc_json_free(doc);
    const char *paints[] = {"[0, 0, 0]", "[1, 1, 1]", "[0.5, 0.25, 1]", "[0, 0]", "[0, 0, 0, 0]", "[0, 0, 1.0001]", "[-0.0001, 0, 0]",
                            "[0, 0, \"0\"]", "[0, 0, null]", "{}", "0"};
    const bool valid[] = {true, true, true, false, false, false, false, false, false, false, false};
    for (int i = 0; i < 11; i++) {
        sc_json *v = doc_of(paints[i]);
        CHECK(sc_skin_paint(v, NULL) == valid[i], "SkinRecipe.paint(%s) is %s", paints[i], valid[i] ? "a paint" : "none");
        sc_json_free(v);
    }
}

/// A figure recipe's parameters from a build and a look, each a JSON object's text.
static sc_json *figure_parameters(const char *build, const char *look) {
    char text[2048];
    snprintf(text, sizeof text, "{\"build\": %s, \"look\": %s, \"poses\": {\"sit\": \"seated\"}, \"anchors\": {\"top\": \"crown\"}}", build, look);
    return doc_of(text);
}

static const char *base_build = "{\"head\": 0.23, \"width\": 0.8, \"depth\": 0.9, \"neck\": 0.2, \"torso\": 1.5, \"thigh\": 1.0, \"shin\": 1.0, "
                                "\"foot\": 0.1, \"upperArm\": 0.7, \"forearm\": 0.6, \"shoulders\": 1.6, \"hips\": 0.9, \"chest\": 0.6, "
                                "\"limb\": 0.1, \"lean\": 0.0}";
static const char *base_look = "{\"skin\": [0.8, 0.6, 0.5], \"shirt\": [0.1, 0.2, 0.3], \"lower\": [0.2, 0.2, 0.2], \"shoes\": [0, 0, 0], "
                               "\"hair\": [0.3, 0.2, 0.1], \"accent\": [1, 1, 1], \"hairStyle\": \"crop\", \"sleeves\": \"short\", "
                               "\"legwear\": \"trousers\", \"accessory\": \"none\", \"pattern\": \"plain\"}";

static void check_figures(void) {
    // FigureBuild.keys and .ranges, read from the Swift, and every bound.
    char *build_text = swift_declaration(BUILD_FILE, "struct FigureBuild:");
    char line[2048], keys[20][40];
    // The keys run over two lines: read the whole property.
    char *keys_text = swift_declaration(BUILD_FILE, "    static let keys");
    int n = 0;
    for (const char *q = keys_text ? strchr(keys_text, '"') : NULL; q && n < 20; q = strchr(q, '"')) {
        const char *e = strchr(q + 1, '"');
        if (!e) {
            break;
        }
        snprintf(keys[n++], 40, "%.*s", (int)(e - q - 1), q + 1);
        q = e + 1;
    }
    free(keys_text);
    bool same = n == 15;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(keys[i], sc_skin_build_keys[i]) == 0;
    }
    CHECK(same, "FigureBuild.keys are the port's, in fc_figure_build's order (%d)", n);
    char *ranges = build_text ? strstr(build_text, "static let ranges") : NULL;
    int found = 0;
    for (int i = 0; ranges && i < 15; i++) {
        char key[48];
        snprintf(key, sizeof key, "\"%s\": ", sc_skin_build_keys[i]);
        const char *at = strstr(ranges, key);
        double lo = at ? strtod(at + strlen(key), NULL) : NAN;
        const char *dots = at ? strstr(at, "...") : NULL;
        double hi = dots ? strtod(dots + 3, NULL) : NAN;
        found += lo == sc_skin_build_ranges[i][0] && hi == sc_skin_build_ranges[i][1];
    }
    CHECK(found == 15, "FigureBuild.ranges, read from the Swift, are the port's (%d of 15)", found);
    free(build_text);
    fc_figure_build b;
    sc_json *build = doc_of(base_build);
    CHECK(sc_skin_build_read(build, &b) && b.head == 0.23f && b.lean == 0, "a build in range reads, each value as Float(n)");
    for (int i = 0; i < 15; i++) {
        sc_json *v = get(build, sc_skin_build_keys[i]);
        double saved = v->number;
        for (int edge = 0; edge < 2; edge++) {
            double bound = sc_skin_build_ranges[i][edge];
            v->number = bound;
            CHECK(sc_skin_build_read(build, &b), "%s at %g is in its closed range", sc_skin_build_keys[i], bound);
            v->number = edge == 0 ? nextafter(bound, -INFINITY) : nextafter(bound, INFINITY);
            CHECK(!sc_skin_build_read(build, &b), "%s just past %g is out of range", sc_skin_build_keys[i], bound);
        }
        v->number = saved;
    }
    sc_json *extra = json_clone(build);
    sc_json_set(extra, "tail", sc_json_double(1));
    CHECK(!sc_skin_build_read(extra, &b), "a build with an unknown key does not read");
    json_remove(extra, "tail");
    json_remove(extra, "lean");
    CHECK(!sc_skin_build_read(extra, &b), "a build without a key does not read");
    sc_json_set(extra, "lean", sc_json_string("0"));
    CHECK(!sc_skin_build_read(extra, &b), "a build with a string for a number does not read");
    sc_json_free(extra);
    sc_json_free(build);

    // FigureLook: each enum's cases, in the Swift's order, read as the library's index; every colour and key checked.
    sc_skin_look look;
    sc_json *look_json = doc_of(base_look);
    CHECK(sc_skin_look_read(look_json, &look) && sc_paint_equal(look.colours[0], sc_paint_make(0.8, 0.6, 0.5)), "a look reads");
    const struct {
        const char *decl, *key;
        size_t offset;
    } enums[] = {
        {"enum HairStyle:", "hairStyle", offsetof(fc_figure_look, hair)},      {"enum Sleeves:", "sleeves", offsetof(fc_figure_look, sleeves)},
        {"enum Legwear:", "legwear", offsetof(fc_figure_look, legwear)},       {"enum Accessory:", "accessory", offsetof(fc_figure_look, accessory)},
        {"enum TorsoPattern:", "pattern", offsetof(fc_figure_look, pattern)},
    };
    for (int e = 0; e < 5; e++) {
        char names[16][40], raws[16][40];
        n = swift_cases(BUILD_FILE, enums[e].decl, names, raws, 16);
        int read = 0;
        for (int i = 0; i < n; i++) {
            sc_json_set(look_json, enums[e].key, sc_json_string(raws[i]));
            read += sc_skin_look_read(look_json, &look) && *(const int *)((const char *)&look.look + enums[e].offset) == i;
        }
        sc_json_set(look_json, enums[e].key, sc_json_string("unknown"));
        CHECK(n > 0 && read == n && !sc_skin_look_read(look_json, &look), "%s's %d cases read as the library's indices, and no other", enums[e].decl + 5, n);
        sc_json_set(look_json, enums[e].key, sc_json_string(raws[0]));
    }
    char *look_text = swift_declaration(BUILD_FILE, "struct FigureLook:");
    n = swift_line(look_text, "static let colourKeys", line, sizeof line) ? swift_string_list(line, "=", keys, 20) : -1;
    same = n == 6;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(keys[i], sc_skin_look_colour_keys[i]) == 0;
    }
    CHECK(same, "FigureLook.colourKeys are the port's, in order");
    free(look_text);
    for (int i = 0; i < 6; i++) {
        sc_json *bad = json_clone(look_json);
        sc_json_set(bad, sc_skin_look_colour_keys[i], strings(1, (const char *const[]){"x"}));
        CHECK(!sc_skin_look_read(bad, &look), "a look whose %s is not a colour does not read", sc_skin_look_colour_keys[i]);
        json_remove(bad, sc_skin_look_colour_keys[i]);
        CHECK(!sc_skin_look_read(bad, &look), "a look without %s does not read", sc_skin_look_colour_keys[i]);
        sc_json_free(bad);
    }
    sc_json_set(look_json, "glow", sc_json_bool(true));
    CHECK(!sc_skin_look_read(look_json, &look), "a look with an unknown key does not read");
    sc_json_free(look_json);

    // FigureRecipe: a figure generator, a build, a look, and poses and anchors that each name a kind.
    sc_json *params = figure_parameters(base_build, base_look);
    sc_skin_recipe recipe = {SC_SKIN_GENERATOR_FIGURE, SC_STYLE_STACKED, params};
    sc_skin_figure f;
    CHECK(sc_skin_figure_read(&recipe, &f) && f.style == SC_STYLE_STACKED && sc_skin_figure_pose(&f, "sit") == FC_POSE_SEATED &&
              sc_skin_figure_anchor(&f, "top") == SC_SKIN_ANCHOR_CROWN && sc_skin_figure_pose(&f, "top") < 0,
          "a figure recipe reads its poses and anchors under its own names");
    sc_skin_figure_free(&f);
    recipe.generator = SC_SKIN_GENERATOR_PROP;
    CHECK(!sc_skin_figure_read(&recipe, &f), "only a figure recipe is a FigureRecipe");
    recipe.generator = SC_SKIN_GENERATOR_FIGURE;
    sc_json_set(get(params, "poses"), "wave", sc_json_string("waving"));
    CHECK(!sc_skin_figure_read(&recipe, &f), "a pose that names no kind refuses the recipe");
    json_remove(get(params, "poses"), "wave");
    sc_json_set(get(params, "anchors"), "hand", sc_json_double(1));
    CHECK(!sc_skin_figure_read(&recipe, &f), "an anchor that is not a kind's name refuses the recipe");
    json_remove(get(params, "anchors"), "hand");
    json_remove(params, "poses");
    CHECK(sc_skin_figure_read(&recipe, &f) && f.pose_count == 0, "no poses object is no poses (the validator then misses each pose)");
    sc_skin_figure_free(&f);
    json_remove(params, "look");
    CHECK(!sc_skin_figure_read(&recipe, &f), "a figure without a look does not read");
    sc_json_free(params);

    // FaceSheet: the defaults, the bounds and the colours, as the Swift's init has them.
    sc_json *faces = doc_of("{\"signals\": [\"pensive\", \"happy\", \"happy\"], \"ink\": [0, 0, 0]}");
    sc_skin_recipe sheet = {SC_SKIN_GENERATOR_FACES, SC_STYLE_ROUNDED, faces};
    sc_skin_face face;
    CHECK(sc_skin_face_read(&sheet, &face) && face.signals == 3 && face.sheet.pupil == 0.075f && face.sheet.eyeSpacing == 0.34f &&
              face.sheet.eyeHeight == 0.1f && face.sheet.mouthHeight == -0.45f && sc_paint_equal(face.ink, sc_paint_make(0, 0, 0)) &&
              sc_paint_equal(face.open, sc_paint_make(0.36, 0.11, 0.11)) && sc_paint_equal(face.tongue, sc_paint_make(0.88, 0.38, 0.48)),
          "a face sheet takes the Swift's defaults, and a repeated signal once");
    const struct {
        const char *key;
        double value;
        bool ok;
    } bounds[] = {{"pupil", 0.02, false},       {"pupil", 0.0201, true},       {"pupil", 0.2, false},       {"pupil", 0.1999, true},
                  {"eyeSpacing", 0.9, false},    {"eyeSpacing", -0.8999, true}, {"eyeHeight", -0.6, false},  {"eyeHeight", 0.5999, true},
                  {"mouthHeight", -0.85, false}, {"mouthHeight", -0.8499, true}, {"mouthHeight", -0.1, false}, {"mouthHeight", -0.1001, true}};
    for (size_t i = 0; i < sizeof bounds / sizeof bounds[0]; i++) {
        sc_json *copy_ = json_clone(faces);
        sc_json_set(copy_, bounds[i].key, sc_json_double(bounds[i].value));
        sc_skin_recipe s2 = {SC_SKIN_GENERATOR_FACES, SC_STYLE_ROUNDED, copy_};
        CHECK(sc_skin_face_read(&s2, &face) == bounds[i].ok, "%s %g is %s (compared as a Float)", bounds[i].key, bounds[i].value,
              bounds[i].ok ? "in bounds" : "out of bounds");
        sc_json_free(copy_);
    }
    sc_json *copy_ = json_clone(faces);
    sc_json_set(copy_, "pupil", sc_json_string("big"));
    sc_skin_recipe s3 = {SC_SKIN_GENERATOR_FACES, SC_STYLE_ROUNDED, copy_};
    CHECK(sc_skin_face_read(&s3, &face) && face.sheet.pupil == 0.075f, "a pupil that is not a number takes the default");
    sc_json_set(copy_, "tongue", strings(1, (const char *const[]){"pink"}));
    CHECK(!sc_skin_face_read(&s3, &face), "a colour that is present must be valid");
    json_remove(copy_, "tongue");
    sc_json_set(copy_, "signals", strings(2, (const char *const[]){"happy", "sleepy"}));
    CHECK(!sc_skin_face_read(&s3, &face), "an unknown signal refuses the sheet");
    sc_json_set(copy_, "signals", sc_json_object());
    CHECK(!sc_skin_face_read(&s3, &face), "signals that are not a list refuse the sheet");
    sc_json_free(copy_);
    sheet.generator = SC_SKIN_GENERATOR_PORTRAIT;
    CHECK(!sc_skin_face_read(&sheet, &face), "only a faces recipe is a FaceSheet");
    sc_json_free(faces);
}

// MARK: skin-json

static void check_json(void) {
    const char *good[] = {"{}", "[]", "0", "-0", "1.5e-3", "\"x\"", "null", "true", " {\"a\": [1, {\"b\": null}]} \n",
                          "\"\\u00e9\\ud83d\\ude00\\n\"", "\"\xc3\xa9\"", "-12.75E+2", "1e308"};
    for (size_t i = 0; i < sizeof good / sizeof good[0]; i++) {
        char error[128] = "";
        sc_json *j = sc_skin_json_parse((const unsigned char *)good[i], strlen(good[i]), error, sizeof error);
        CHECK(j != NULL, "%s is JSON: %s", good[i], error);
        sc_json_free(j);
    }
    const struct {
        const char *text;
        size_t size;
        const char *why;  // the engine's message, so that each rule is seen to refuse its case
    } bad[] = {
        {"", 0, "an unexpected end"},
        {"{", 1, "an object key that is not a string"},
        {"{\"a\": 1,}", 9, "an object key that is not a string"},
        {"[1, 2,]", 7, "an unexpected character"},
        {"01", 2, "text after the value"},
        {"1.", 2, "a bad number"},
        {".5", 2, "an unexpected character"},
        {"+1", 2, "an unexpected character"},
        {"1e", 2, "a bad number"},
        {"NaN", 3, "an unexpected character"},
        {"Infinity", 8, "an unexpected character"},
        {"1e400", 5, "a number no Double holds"},
        {"-1e400", 6, "a number no Double holds"},
        {"'a'", 3, "an unexpected character"},
        {"{a: 1}", 6, "an object key that is not a string"},
        {"// c\n{}", 7, "an unexpected character"},
        {"{} x", 4, "text after the value"},
        {"\"\\x\"", 4, "a bad escape"},
        {"\"\\ud83d\"", 8, "a lone high surrogate"},
        {"\"\\ude00\"", 8, "a lone low surrogate"},
        {"\"\\ud83dx\"", 9, "a lone high surrogate"},
        {"\"\\u0000\"", 8, "a NUL character in a string"},
        {"\"a\tb\"", 5, "a control character in a string"},
        {"\"\x01\"", 3, "a control character in a string"},
        {"{\"a\": 1, \"a\": 2}", 16, "a key twice in one object"},
        {"[{\"b\": {\"c\": 1, \"c\": 1}}]", 25, "a key twice in one object"},
        {"\xef\xbb\xbf{}", 5, "a byte order mark"},
        {"\"\xc0\xaf\"", 4, "not UTF-8"},
        {"\"\xed\xa0\x80\"", 5, "not UTF-8"},
        {"\"\xf4\x90\x80\x80\"", 6, "not UTF-8"},
        {"\"\xe2\x82\"", 4, "not UTF-8"},
        {"\"\x80\"", 3, "not UTF-8"},
        {"{}\0", 3, "text after the value"},
        {"tru", 3, "an unexpected character"},
        {"nul", 3, "an unexpected character"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        char error[128] = "";
        sc_json *j = sc_skin_json_parse((const unsigned char *)bad[i].text, bad[i].size, error, sizeof error);
        CHECK(j == NULL && strcmp(error, bad[i].why) == 0, "case %zu is refused as %s: %s", i, bad[i].why, error);
        sc_json_free(j);
    }
    char deep[500];
    memset(deep, '[', 250);
    memset(deep + 250, ']', 250);
    CHECK(sc_skin_json_parse((const unsigned char *)deep, 500, NULL, 0) == NULL, "250 nested arrays are too deep");
    // The limit is 200 levels; values side by side do not add up.
    char limit[402];
    memset(limit, '[', 200);
    memset(limit + 200, ']', 200);
    sc_json *at_limit = sc_skin_json_parse((const unsigned char *)limit, 400, NULL, 0);
    CHECK(at_limit != NULL, "200 nested arrays are not too deep");
    sc_json_free(at_limit);
    memset(limit, '[', 201);
    memset(limit + 201, ']', 201);
    CHECK(sc_skin_json_parse((const unsigned char *)limit, 402, NULL, 0) == NULL, "201 nested arrays are too deep");
    char flat[4002];
    flat[0] = '[';
    for (int i = 0; i < 1000; i++) {
        memcpy(flat + 1 + 4 * i, "[1],", 4);
    }
    flat[4001] = ']';  // a thousand values and a trailing comma
    char wide_error[128] = "";
    sc_json *wide = sc_skin_json_parse((const unsigned char *)flat, 4002, wide_error, sizeof wide_error);
    CHECK(!wide && strcmp(wide_error, "an unexpected character") == 0, "a trailing comma after a thousand values: %s", wide_error);
    sc_json_free(wide);
    flat[4000] = ']';  // the last comma closes the array
    wide = sc_skin_json_parse((const unsigned char *)flat, 4001, wide_error, sizeof wide_error);
    CHECK(wide && wide->type == SC_JSON_ARRAY && wide->count == 1000, "a thousand arrays side by side: %s", wide_error);
    sc_json_free(wide);
    sc_json *j = sc_skin_json_parse((const unsigned char *)"\"\\ud83d\\ude00\"", 14, NULL, 0);
    CHECK(j && strcmp(j->string, "\xf0\x9f\x98\x80") == 0, "a surrogate pair is one scalar");
    sc_json_free(j);
    int64_t v;
    const struct {
        const char *text;
        bool ok;
        int64_t value;
    } ints[] = {{"3", true, 3}, {"3.0", true, 3}, {"-7", true, -7}, {"3.5", false, 0}, {"999999999999999", true, 999999999999999},
                {"1e15", false, 0}, {"\"3\"", false, 0}, {"true", false, 0}, {"-0", true, 0}};
    for (size_t i = 0; i < sizeof ints / sizeof ints[0]; i++) {
        sc_json *n = doc_of(ints[i].text);
        bool ok = sc_skin_json_int(n, &v);
        CHECK(ok == ints[i].ok && (!ok || v == ints[i].value), "JSONValue.int of %s", ints[i].text);
        sc_json_free(n);
    }

    // SkinPath.isConfined.
    char long_path[200];
    memset(long_path, 'a', 161);
    long_path[161] = 0;
    const struct {
        const char *path;
        bool ok;
    } paths[] = {{"recipes/a.json", true}, {"a", true},       {"A_b-c.d/e", true},  {".hidden", true},  {"a..b", true},
                 {"", false},              {"/abs", false},   {"../x", false},      {"a/../b", false},  {"./a", false},
                 {"a/.", false},           {"a//b", false},   {"a/", false},        {"a\\b", false},    {"c:x", false},
                 {"https://x/y", false},   {"a b", false},    {"\xc3\xa9", false},  {"a?b", false},     {long_path, false},
                 {long_path + 1, true}};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        CHECK(sc_skin_path_confined(paths[i].path) == paths[i].ok, "\"%.40s\" is %sconfined", paths[i].path, paths[i].ok ? "" : "not ");
    }

    // SkinMemory confines its reads too, and a put replaces.
    sc_skin_source m;
    sc_skin_memory(&m, "m");
    sc_skin_memory_put(&m, "a.json", (const unsigned char *)"1", 1);
    sc_skin_memory_put(&m, "a.json", (const unsigned char *)"22", 2);
    size_t size = 0;
    unsigned char *bytes = sc_skin_source_read(&m, "a.json", &size);
    CHECK(bytes && size == 2 && memcmp(bytes, "22", 2) == 0 && m.count == 1, "a memory package's put replaces the file");
    free(bytes);
    CHECK(!sc_skin_source_read(&m, "./a.json", &size), "a memory package refuses an unconfined path");
    sc_skin_source_free(&m);

#if !defined(_WIN32)
    // SkinDirectory: inside the root only, symbolic links resolved.
    char root[1024], outside[1024];
    snprintf(root, sizeof root, "%s/skin-directory/package", scratch_root);
    snprintf(outside, sizeof outside, "%s/skin-directory/outside.json", scratch_root);
    char parent[1024];
    snprintf(parent, sizeof parent, "%s/skin-directory", scratch_root);
    mkdir(scratch_root, 0755);
    mkdir(parent, 0755);
    mkdir(root, 0755);
    char sub[1100];
    snprintf(sub, sizeof sub, "%s/recipes", root);
    mkdir(sub, 0755);
    FILE *f = fopen(outside, "wb");
    if (f) {
        fputs("{}", f);
        fclose(f);
    }
    snprintf(sub, sizeof sub, "%s/recipes/inside.json", root);
    f = fopen(sub, "wb");
    if (f) {
        fputs("[1]", f);
        fclose(f);
    }
    char link_out[1100], link_in[1100];
    snprintf(link_out, sizeof link_out, "%s/escape.json", root);
    snprintf(link_in, sizeof link_in, "%s/alias.json", root);
    unlink(link_out);
    unlink(link_in);
    bool linked = symlink(outside, link_out) == 0 && symlink("recipes/inside.json", link_in) == 0;
    sc_skin_source d;
    sc_skin_directory(&d, root);
    CHECK(strcmp(d.label, "package") == 0, "a directory's label is its last component: %s", d.label);
    bytes = sc_skin_source_read(&d, "recipes/inside.json", &size);
    CHECK(bytes && size == 3, "a file inside the root reads");
    free(bytes);
    bytes = sc_skin_source_read(&d, "alias.json", &size);
    CHECK(linked && bytes && size == 3, "a link that stays inside the root reads");
    free(bytes);
    bytes = sc_skin_source_read(&d, "escape.json", &size);
    CHECK(linked && !bytes, "a link that leaves the root does not");
    free(bytes);
    // A sibling folder whose name starts with the root's is outside it too.
    char sibling[1100], sibling_file[1200], link_sibling[1100];
    snprintf(sibling, sizeof sibling, "%s-other", root);
    mkdir(sibling, 0755);
    snprintf(sibling_file, sizeof sibling_file, "%s/file.json", sibling);
    f = fopen(sibling_file, "wb");
    if (f) {
        fputs("{}", f);
        fclose(f);
    }
    snprintf(link_sibling, sizeof link_sibling, "%s/sibling.json", root);
    unlink(link_sibling);
    bool sibling_linked = symlink(sibling_file, link_sibling) == 0;
    bytes = sc_skin_source_read(&d, "sibling.json", &size);
    CHECK(sibling_linked && !bytes, "a link into a sibling that shares the root's name is outside the root");
    free(bytes);
    CHECK(!sc_skin_source_read(&d, "../outside.json", &size) && !sc_skin_source_read(&d, "recipes", &size) &&
              !sc_skin_source_read(&d, "missing.json", &size),
          "a parent step, a directory and a missing file read nothing");
    sc_skin_source copy_;
    sc_skin_source_copy(&copy_, &d);
    bytes = sc_skin_source_read(&copy_, "recipes/inside.json", &size);
    CHECK(copy_.root && bytes && size == 3, "a directory's copy reads the same directory");
    free(bytes);
    sc_skin_source_free(&copy_);
    sc_skin_source_free(&d);
    sc_skin_directory(&d, "/tmp/");
    CHECK(strcmp(d.label, "tmp") == 0, "a root's trailing slash is not its label: %s", d.label);
    sc_skin_source_free(&d);
#endif
}

// MARK: skin-validator

static void check_sha256_vectors(void) {
    // SkinTests.sha256MatchesTheStandardVectors
    char hex[65];
    sc_sha256_hex("abc", 3, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "abc");
    sc_sha256_hex("", 0, hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "the empty message");
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    sc_sha256_hex(two, strlen(two), hex);
    CHECK(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "the 448-bit message");
    char a[1000];
    memset(a, 'a', sizeof a);
    sc_sha256_hex(a, sizeof a, hex);
    CHECK(strcmp(hex, "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3") == 0, "a thousand a's");
    unsigned char ramp[768];
    for (int i = 0; i < 768; i++) {
        ramp[i] = (unsigned char)(i % 256);
    }
    sc_sha256_hex(ramp, sizeof ramp, hex);
    CHECK(strcmp(hex, "f3a25aa93aa2fbba28d79260535bbd6a5eb0fc1c24a8b0f04e12b484c1dfe363") == 0, "three ramps of every byte");
}

static bool has_prefix(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

static void check_bundled_resolve(void) {
    // SkinTests.bothBundledPackagesResolveEveryRoleOnTheirOwn
    sc_skin *staged[SC_SKIN_BUNDLED] = {NULL};
    for (int i = 0; i < SC_SKIN_BUNDLED; i++) {
        const sc_skin_pin *pin = &sc_skin_pins[i];
        sc_skin_rejection r;
        sc_skin *skin = sc_skin_stage(skins(), pin->id, &sc_skin_budget_phone, NULL, &r);
        char *d = skin ? NULL : sc_skin_rejection_describe(&r);
        CHECK(skin != NULL, "%s stages: %s", pin->id, d ? d : "");
        free(d);
        sc_skin_rejection_free(&r);
        staged[i] = skin;
        if (!skin) {
            continue;
        }
        CHECK(strcmp(skin->id, pin->id) == 0 && skin->revision == pin->revision && strcmp(skin->digest, pin->digest) == 0,
              "%s r%lld is the pinned package: %s", skin->id, (long long)skin->revision, skin->digest);
        int unbound = 0;
        for (int role = 0; role < SC_SKIN_ROLES; role++) {
            bool bound = skin->has_recipe[role] || skin->services[role] >= 0 || skin->people_count[role] > 0;
            unbound += !bound;
            CHECK(bound, "%s leaves %s unbound", pin->id, sc_skin_role_names[role]);
        }
        int services = 0;
        for (int role = 0; role < SC_SKIN_ROLES; role++) {
            services += skin->services[role] >= 0;
        }
        CHECK(services == 5 && skin->services[SC_SKIN_ROLE_PERFORMER_MASCOT] >= 0 && skin->services[SC_SKIN_ROLE_PERFORMER_DRIVER] >= 0 &&
                  skin->services[SC_SKIN_ROLE_DISPLAY_NATIVE_GAME] >= 0 && skin->services[SC_SKIN_ROLE_DISPLAY_PHONE] >= 0 &&
                  skin->services[SC_SKIN_ROLE_EFFECT_LENS] >= 0,
              "%s's services are the mascot, the driver, the native game, the phone and the lens", pin->id);
        // Every person variant supports every required pose, anchor and expression.
        float pupil = -1;
        int pupils = 0;
        for (int role = 0; role < SC_SKIN_ROLES; role++) {
            for (int v = 0; v < skin->people_count[role]; v++) {
                const sc_skin_person *p = &skin->people[role][v];
                bool spectator = has_prefix(sc_skin_role_names[role], "spectator.");
                int poses = 0, anchors = 0;
                for (int k = 0; k < 8; k++) {
                    poses += p->poses[k] != NULL;
                }
                for (int k = 0; k < SC_SKIN_ANCHORS; k++) {
                    anchors += p->anchors[k] != NULL;
                }
                bool all_poses = true, all_anchors = true;
                for (int k = 0; k < (spectator ? 5 : 3); k++) {
                    all_poses = all_poses && p->poses[spectator ? sc_skin_spectator_poses[k] : sc_skin_field_poses[k]];
                }
                for (int k = 0; k < (spectator ? 11 : 9); k++) {
                    all_anchors = all_anchors && p->anchors[spectator ? sc_skin_spectator_anchors[k] : sc_skin_field_anchors[k]];
                }
                CHECK(all_poses && all_anchors && poses == (spectator ? 5 : 3) && anchors == (spectator ? 11 : 9), "%s", p->id);
                CHECK(p->face.signals == 0x3f, "%s shows every signal", p->id);
                if (pupil != p->face.sheet.pupil) {
                    pupils++;
                    pupil = p->face.sheet.pupil;
                }
            }
        }
        CHECK(pupils == 1, "one pupil size per package, the same for every age study (%d)", pupils);
        CHECK(skin->bytes <= sc_skin_budget_phone.max_package_bytes && skin->estimated_instances <= sc_skin_budget_phone.max_instances,
              "%s fits the phone's budget: %lld bytes, about %lld instances", pin->id, (long long)skin->bytes, (long long)skin->estimated_instances);
        int records = 0;
        for (int k = 0; k < skin->provenance_count; k++) {
            records += has_prefix(skin->provenance[k].record, "CB-");
        }
        CHECK(skin->provenance_count > 0 && records == skin->provenance_count, "every resource names its contribution record");
        (void)unbound;
    }
    if (staged[0] && staged[1]) {
        const sc_skin_recipe *field = sc_skin_recipe_for(staged[0], SC_SKIN_ROLE_SIGNAL_THOUGHT);
        const sc_skin_recipe *shapes = sc_skin_recipe_for(staged[1], SC_SKIN_ROLE_SIGNAL_THOUGHT);
        CHECK(field && field->style == SC_STYLE_ROUNDED && shapes && shapes->style == SC_STYLE_STACKED, "Field's thought is rounded, Shapes' stacked");
        int shared = 0;
        for (int r = 0; r < SC_SKIN_ROLES; r++) {
            for (int a = 0; a < staged[0]->people_count[r]; a++) {
                for (int r2 = 0; r2 < SC_SKIN_ROLES; r2++) {
                    for (int b = 0; b < staged[1]->people_count[r2]; b++) {
                        shared += strcmp(staged[0]->people[r][a].id, staged[1]->people[r2][b].id) == 0;
                    }
                }
            }
        }
        CHECK(shared == 0, "the packages' variants share no identifier");
    }
    for (int i = 0; i < SC_SKIN_BUNDLED; i++) {
        sc_skin_free(staged[i]);
    }
}

// The edits aDefectivePackageIsRejectedAsAUnit makes, each a function of the document it changes.

static void set_schema_two(sc_json *m, void *c) {
    (void)c;
    sc_json_set(m, "schema", sc_json_int(2));
}

static void drop_left_grip(sc_json *roles, void *c) {
    (void)c;
    sc_json *list = get(roles, "spectator.adult");
    if (list && list->count > 0) {
        json_remove(get(list->items[0], "anchors"), "leftGrip");
    }
}

static void signals_without_tongue_out(sc_json *p, void *c) {
    (void)c;
    const char *five[] = {"pensive", "happy", "alarmed", "whistling", "exasperated"};
    sc_json_set(p, "signals", strings(5, five));
}

static void duplicate_first_entry(sc_json *resources, void *c) {
    (void)c;
    sc_json_append(resources, json_clone(resources->items[0]));
}

static void bun_path(sc_json *resources, void *c) {
    sc_json *e = entry_with(resources, "field-bun");
    if (e) {
        sc_json_set(e, "path", sc_json_string((const char *)c));
    }
}

static void bun_mustard_cycle(sc_json *resources, void *c) {
    (void)c;
    sc_json *bun = entry_with(resources, "field-bun"), *mustard = entry_with(resources, "field-mustard");
    if (bun && mustard) {
        sc_json_set(bun, "uses", strings(1, (const char *const[]){"field-mustard"}));
        sc_json_set(mustard, "uses", strings(1, (const char *const[]){"field-bun"}));
    }
}

static void remove_role(sc_json *roles, void *c) { json_remove(roles, (const char *)c); }

static void empty_teen(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "spectator.teen", sc_json_array());
}

static void bun_script(sc_json *resources, void *c) {
    (void)c;
    sc_json *e = entry_with(resources, "field-bun");
    if (e) {
        sc_json_set(e, "kind", sc_json_string("script"));
    }
}

static void hot_dog_faces(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "prop.hotDog", sc_json_string("field-faces"));
}

static void check_defective(void) {
    // SkinTests.aDefectivePackageIsRejectedAsAUnit
    pkg base;
    if (!pkg_copy("field", &base)) {
        CHECK(false, "the Field package copies into memory");
        return;
    }
    CHECK(validates(&base.files), "the copy validates");
    char description[4096];
    typedef struct defect_case {
        const char *name;
        pkg copy;
        sc_skin_reason reason;
        const char *text;
    } defect_case;
    defect_case cases[13];
    int n = 0;

    cases[n] = (defect_case){"unknown schema", pkg_clone(&base), SC_SKIN_UNKNOWN_SCHEMA, NULL};
    pkg_edit_manifest(&cases[n++].copy, set_schema_two, NULL);

    cases[n] = (defect_case){"missing hand anchor", pkg_clone(&base), SC_SKIN_MISSING_ANCHOR, "leftGrip"};
    pkg_edit_roles(&cases[n++].copy, drop_left_grip, NULL);

    cases[n] = (defect_case){"incomplete expression set", pkg_clone(&base), SC_SKIN_MISSING_EXPRESSION, "tongueOut"};
    pkg_edit_recipe(&cases[n++].copy, "field-faces", signals_without_tongue_out, NULL);

    cases[n] = (defect_case){"corrupt digest", pkg_clone(&base), SC_SKIN_BAD_DIGEST, NULL};
    {
        const char *path = pkg_path_of(&cases[n].copy, "field-hot-dog");
        size_t size;
        unsigned char *bytes = path ? sc_skin_source_read(&cases[n].copy.files, path, &size) : NULL;
        if (bytes) {
            unsigned char *more = realloc(bytes, size + 1);
            more[size] = ' ';
            sc_skin_memory_put(&cases[n].copy.files, path, more, size + 1);
            free(more);
        }
        n++;
    }

    cases[n] = (defect_case){"duplicate ID", pkg_clone(&base), SC_SKIN_DUPLICATE_ID, NULL};
    pkg_edit_catalog(&cases[n++].copy, duplicate_first_entry, NULL);

    cases[n] = (defect_case){"path traversal", pkg_clone(&base), SC_SKIN_PATH_OUTSIDE_BUNDLE, "../shapes/manifest.json"};
    pkg_edit_catalog(&cases[n++].copy, bun_path, "../shapes/manifest.json");

    cases[n] = (defect_case){"remote location", pkg_clone(&base), SC_SKIN_PATH_OUTSIDE_BUNDLE, "https://example.invalid/bun.json"};
    pkg_edit_catalog(&cases[n++].copy, bun_path, "https://example.invalid/bun.json");

    cases[n] = (defect_case){"cyclic reference", pkg_clone(&base), SC_SKIN_CYCLIC_REFERENCE, NULL};
    pkg_edit_catalog(&cases[n++].copy, bun_mustard_cycle, NULL);

    cases[n] = (defect_case){"oversized resource", pkg_clone(&base), SC_SKIN_OVER_BUDGET, NULL};
    {
        const char *path = pkg_path_of(&cases[n].copy, "field-bun");
        size_t size;
        unsigned char *bytes = path ? sc_skin_source_read(&cases[n].copy.files, path, &size) : NULL;
        if (bytes) {
            unsigned char *more = realloc(bytes, size + 70000);
            memset(more + size, ' ', 70000);
            pkg_replace(&cases[n].copy, "field-bun", more, size + 70000);
            free(more);
        }
        n++;
    }

    cases[n] = (defect_case){"missing mandatory role", pkg_clone(&base), SC_SKIN_MISSING_ROLE, NULL};
    pkg_edit_roles(&cases[n++].copy, remove_role, "prop.glove");

    cases[n] = (defect_case){"silently empty mapping", pkg_clone(&base), SC_SKIN_EMPTY_BINDING, NULL};
    pkg_edit_roles(&cases[n++].copy, empty_teen, NULL);

    cases[n] = (defect_case){"script resource", pkg_clone(&base), SC_SKIN_UNSUPPORTED_RESOURCE, "kind script"};
    pkg_edit_catalog(&cases[n++].copy, bun_script, NULL);

    cases[n] = (defect_case){"wrong generator", pkg_clone(&base), SC_SKIN_WRONG_GENERATOR, "faces"};
    pkg_edit_roles(&cases[n++].copy, hot_dog_faces, NULL);

    for (int i = 0; i < n; i++) {
        bool ok = rejected_with(&cases[i].copy.files, cases[i].reason, cases[i].text, description, sizeof description);
        CHECK(ok, "%s is rejected with %s: %.500s", cases[i].name, sc_skin_reason_names[cases[i].reason], description);
        pkg_free(&cases[i].copy);
    }

    // The whole description of two: the Swift's wording for an issue, its role and its resource.
    pkg missing = pkg_clone(&base);
    pkg_edit_roles(&missing, remove_role, "prop.glove");
    rejected_with(&missing.files, SC_SKIN_MISSING_ROLE, NULL, description, sizeof description);
    CHECK(strcmp(description, "field r3 rejected: field r3 prop.glove: missingRole") == 0, "%s", description);
    pkg_free(&missing);
    pkg cycle = pkg_clone(&base);
    pkg_edit_catalog(&cycle, bun_mustard_cycle, NULL);
    rejected_with(&cycle.files, SC_SKIN_CYCLIC_REFERENCE, NULL, description, sizeof description);
    CHECK(strcmp(description, "field r3 rejected: field r3 [field-bun]: cyclicReference([\"field-bun\", \"field-mustard\"])") == 0, "%s",
          description);
    pkg_free(&cycle);
    pkg_free(&base);
}

// Each remaining reason, and the places the Swift raises the ones above, with its wording.

typedef struct defect {
    const char *name;
    void (*make)(pkg *p);
    const char *issue;
} defect;

static void no_manifest(pkg *p) {
    sc_skin_source_free(&p->files);
    sc_skin_memory(&p->files, "empty");
}
static void manifest_array(pkg *p) { pkg_put_text(p, "manifest.json", "[1]"); }
static void manifest_not_json(pkg *p) { pkg_put_text(p, "manifest.json", "{\"schema\": 1,}"); }
static void edit_manifest_field(pkg *p, const char *key, sc_json *value) {
    sc_json *m = pkg_json(p, "manifest.json");
    if (value) {
        sc_json_set(m, key, value);
    } else {
        json_remove(m, key);
    }
    pkg_write(p, "manifest.json", m);
    sc_json_free(m);
}
static void manifest_no_schema(pkg *p) { edit_manifest_field(p, "schema", NULL); }
static void manifest_bad_id(pkg *p) { edit_manifest_field(p, "id", sc_json_string("Field")); }
static void manifest_zero_revision(pkg *p) { edit_manifest_field(p, "revision", sc_json_int(0)); }
static void manifest_extra(pkg *p) {
    edit_manifest_field(p, "zeta", sc_json_null());
    edit_manifest_field(p, "author", sc_json_null());
}
static void manifest_bad_catalog(pkg *p) { edit_manifest_field(p, "catalog", sc_json_string("../x")); }
static void manifest_missing_catalog_file(pkg *p) { edit_manifest_field(p, "catalog", sc_json_string("nowhere")); }
static void catalog_schema(pkg *p) {
    sc_json *c = pkg_json(p, p->catalog);
    sc_json_set(c, "schema", sc_json_double(1.5));
    pkg_write(p, p->catalog, c);
    sc_json_free(c);
}
static void catalog_id(pkg *p) {
    sc_json *c = pkg_json(p, p->catalog);
    json_remove(c, "id");
    pkg_write(p, p->catalog, c);
    sc_json_free(c);
}
static void unknown_role(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "venue.moat", sc_json_string("field-shell"));
}
static void role_unknown(pkg *p) { pkg_edit_roles(p, unknown_role, NULL); }
static void empty_string(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "prop.bat", sc_json_string(""));
}
static void role_empty_string(pkg *p) { pkg_edit_roles(p, empty_string, NULL); }
static void number_binding(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "prop.bat", sc_json_int(7));
}
static void role_number(pkg *p) { pkg_edit_roles(p, number_binding, NULL); }
static void service_extra(sc_json *roles, void *c) {
    (void)c;
    sc_json *s = sc_json_object();
    sc_json_set(s, "service", sc_json_string("phone.explorer"));
    sc_json_set(s, "version", sc_json_int(2));
    sc_json_set(roles, "display.phone", s);
}
static void role_service_extra(pkg *p) { pkg_edit_roles(p, service_extra, NULL); }
static void wrong_service(sc_json *roles, void *c) {
    (void)c;
    sc_json *s = sc_json_object();
    sc_json_set(s, "service", sc_json_string("baseline.flame"));
    sc_json_set(roles, "performer.mascot", s);
}
static void role_wrong_service(pkg *p) { pkg_edit_roles(p, wrong_service, NULL); }
static void person_resource(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "spectator.teen", sc_json_string("field-faces"));
}
static void role_person_resource(pkg *p) { pkg_edit_roles(p, person_resource, NULL); }
static void single_variants(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(roles, "prop.bat", json_clone(teen));
}
static void role_single_variants(pkg *p) { pkg_edit_roles(p, single_variants, NULL); }
static void incomplete(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    json_remove(teen->items[0], "closeUp");
}
static void role_incomplete(pkg *p) { pkg_edit_roles(p, incomplete, NULL); }
static void unresolved(sc_json *roles, void *c) {
    (void)c;
    sc_json_set(roles, "prop.bat", sc_json_string("field-cricket-bat"));
}
static void role_unresolved(pkg *p) { pkg_edit_roles(p, unresolved, NULL); }
static void variant_world(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(teen->items[0], "world", sc_json_string("f-nobody"));
}
static void role_variant_world(pkg *p) { pkg_edit_roles(p, variant_world, NULL); }
static void variant_bad_id(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(teen->items[0], "variant", sc_json_string("Teen"));
}
static void role_variant_bad_id(pkg *p) { pkg_edit_roles(p, variant_bad_id, NULL); }
static void variant_twice(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen"), *adult = get(roles, "spectator.adult");
    sc_json_append(adult, json_clone(teen->items[0]));
}
static void role_variant_twice(pkg *p) { pkg_edit_roles(p, variant_twice, NULL); }
static void variant_world_faces(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(teen->items[0], "world", sc_json_string("field-faces"));
}
static void role_variant_world_faces(pkg *p) { pkg_edit_roles(p, variant_world_faces, NULL); }
static void variant_close_up(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(teen->items[0], "closeUp", sc_json_string("field-faces"));
}
static void role_variant_close_up(pkg *p) { pkg_edit_roles(p, variant_close_up, NULL); }
static void variant_expressions(sc_json *roles, void *c) {
    (void)c;
    sc_json *teen = get(roles, "spectator.teen");
    sc_json_set(teen->items[0], "expressions", sc_json_string("field-portrait"));
}
static void role_variant_expressions(pkg *p) { pkg_edit_roles(p, variant_expressions, NULL); }
static void drop_pose(sc_json *roles, void *c) {
    (void)c;
    sc_json *pitcher = get(roles, "field.pitcher");
    json_remove(get(pitcher->items[0], "poses"), "track");
}
static void role_drop_pose(pkg *p) { pkg_edit_roles(p, drop_pose, NULL); }
static void pose_to_other_kind(sc_json *roles, void *c) {
    (void)c;
    // The variant maps request to the recipe's seated pose: a name the recipe has, for another kind.
    sc_json *teen = get(roles, "spectator.teen");
    sc_json *poses = get(teen->items[0], "poses");
    const sc_json *seated = sc_json_get(poses, "seated");
    sc_json_set(poses, "request", sc_json_string(seated->string));
}
static void role_pose_to_other_kind(pkg *p) { pkg_edit_roles(p, pose_to_other_kind, NULL); }
static void bigger_pupil(sc_json *params, void *c) {
    (void)c;
    sc_json_set(params, "pupil", sc_json_double(0.09));
}
static void second_pupil(pkg *p) {
    // A second face sheet with its own pupil, for the teens alone.
    const char *path = pkg_path_of(p, "field-faces");
    size_t size;
    unsigned char *bytes = path ? sc_skin_source_read(&p->files, path, &size) : NULL;
    if (!bytes) {
        return;
    }
    sc_skin_memory_put(&p->files, "recipes/field-faces-two.json", bytes, size);
    char digest[65];
    sc_sha256_hex(bytes, size, digest);
    free(bytes);
    sc_json *c = pkg_json(p, p->catalog);
    sc_json *e = json_clone(entry_with(get(c, "resources"), "field-faces"));
    sc_json_set(e, "id", sc_json_string("field-faces-two"));
    sc_json_set(e, "path", sc_json_string("recipes/field-faces-two.json"));
    sc_json_set(e, "sha256", sc_json_string(digest));
    sc_json_append(get(c, "resources"), e);
    pkg_write(p, p->catalog, c);
    sc_json_free(c);
    pkg_edit_recipe(p, "field-faces-two", bigger_pupil, NULL);
    sc_json *m = pkg_json(p, "manifest.json");
    sc_json *teens = get(get(m, "roles"), "spectator.teen");
    for (int i = 0; teens && i < teens->count; i++) {
        sc_json_set(teens->items[i], "expressions", sc_json_string("field-faces-two"));
    }
    pkg_write(p, "manifest.json", m);
    sc_json_free(m);
}
static void entry_without_id(sc_json *resources, void *c) {
    (void)c;
    sc_json *e = json_clone(resources->items[0]);
    json_remove(e, "id");
    sc_json_append(resources, e);
}
static void catalog_entry_without_id(pkg *p) { pkg_edit_catalog(p, entry_without_id, NULL); }
static void variant_long_id(sc_json *roles, void *c) {
    (void)c;
    char id[70];
    memset(id, 'a', 65);
    id[65] = 0;
    sc_json_set(get(roles, "spectator.teen")->items[0], "variant", sc_json_string(id));
}
static void role_variant_long_id(pkg *p) { pkg_edit_roles(p, variant_long_id, NULL); }
static void odd_key(sc_json *roles, void *c) {
    (void)c;
    // The writer spells ESC with an escape, so the manifest stays JSON.
    sc_json_set(roles, "it's\x1b", sc_json_string("field-bat"));
}
static void role_odd_key(pkg *p) { pkg_edit_roles(p, odd_key, NULL); }
static void catalog_path_out(pkg *p) { pkg_edit_catalog(p, bun_path, "recipes/../x.json"); }
static void entry_extra(sc_json *resources, void *c) {
    (void)c;
    sc_json *e = entry_with(resources, "field-bun");
    sc_json_set(e, "size", sc_json_int(1));
    sc_json_set(e, "notes", sc_json_string(""));
}
static void catalog_entry_extra(pkg *p) { pkg_edit_catalog(p, entry_extra, NULL); }
static void entry_no_path(sc_json *resources, void *c) {
    (void)c;
    json_remove(entry_with(resources, "field-bun"), "path");
}
static void catalog_entry_no_path(pkg *p) { pkg_edit_catalog(p, entry_no_path, NULL); }
static void entry_bad_sha(sc_json *resources, void *c) {
    sc_json_set(entry_with(resources, "field-bun"), "sha256", sc_json_string((const char *)c));
}
static void catalog_upper_sha(pkg *p) {
    pkg_edit_catalog(p, entry_bad_sha, "CB5A3B8B643297021B5A726DCD456D6316528C44FCFC70EB952CFF6F42CB7071");
}
static void catalog_short_sha(pkg *p) { pkg_edit_catalog(p, entry_bad_sha, "cb5a3b"); }
/// Fullwidth digits pass the Swift's isHexDigit, so the digest is compared, and differs.
static void catalog_fullwidth_sha(pkg *p) {
    char sha[64 * 3 + 1] = "";
    for (int i = 0; i < 64; i++) {
        strcat(sha, "\xef\xbc\x90");  // U+FF10 FULLWIDTH DIGIT ZERO
    }
    pkg_edit_catalog(p, entry_bad_sha, sha);
}
static void entry_no_provenance(sc_json *resources, void *c) {
    (void)c;
    sc_json_set(entry_with(resources, "field-bun"), "provenance", sc_json_string(""));
}
static void catalog_no_provenance(pkg *p) { pkg_edit_catalog(p, entry_no_provenance, NULL); }
static void entry_dangling(sc_json *resources, void *c) {
    (void)c;
    sc_json *bun = entry_with(resources, "field-bun");
    sc_json_set(bun, "uses", strings(2, (const char *const[]){"field-nothing", "field-mustard"}));
    sc_json_set(bun, "fallback", sc_json_string("field-gone"));
}
static void catalog_dangling(pkg *p) { pkg_edit_catalog(p, entry_dangling, NULL); }
static void entry_double_cycle(sc_json *resources, void *c) {
    (void)c;
    sc_json *bun = entry_with(resources, "field-bun"), *mustard = entry_with(resources, "field-mustard");
    sc_json_set(bun, "uses", strings(1, (const char *const[]){"field-mustard"}));
    sc_json_set(mustard, "uses", strings(2, (const char *const[]){"field-bun", "field-bun"}));
}
static void catalog_double_cycle(pkg *p) { pkg_edit_catalog(p, entry_double_cycle, NULL); }
static void entry_fallback_cycle(sc_json *resources, void *c) {
    (void)c;
    sc_json_set(entry_with(resources, "field-bun"), "fallback", sc_json_string("field-bun"));
}
static void catalog_self_fallback(pkg *p) { pkg_edit_catalog(p, entry_fallback_cycle, NULL); }
static void recipe_unreadable(pkg *p) {
    const char *bad = "{\"generator\": \"prop\",, }";
    pkg_replace(p, "field-bun", (const unsigned char *)bad, strlen(bad));
}
static void recipe_missing_file(pkg *p) {
    const char *path = pkg_path_of(p, "field-bun");
    sc_skin_source rest;
    sc_skin_memory(&rest, "copy");
    for (int i = 0; path && i < p->files.count; i++) {
        if (strcmp(p->files.paths[i], path) != 0) {
            sc_skin_memory_put(&rest, p->files.paths[i], p->files.files[i], p->files.sizes[i]);
        }
    }
    sc_skin_source_free(&p->files);
    p->files = rest;
}
static void colour_out(sc_json *params, void *c) {
    (void)c;
    sc_json *colors = get(params, "colors");
    sc_json *bad = sc_json_array();
    sc_json_append(bad, sc_json_double(0.5));
    sc_json_append(bad, sc_json_double(1.5));
    sc_json_append(bad, sc_json_double(0));
    sc_json_set(colors, "bun", bad);
}
static void recipe_colour_out(pkg *p) { pkg_edit_recipe(p, "field-bun", colour_out, NULL); }

static void check_reasons(void) {
    pkg base;
    if (!pkg_copy("field", &base)) {
        CHECK(false, "the Field package copies into memory");
        return;
    }
    const defect defects[] = {
        {"no manifest", no_manifest, "unknown r0: unreadable(\"manifest.json\")"},
        {"a manifest that is no object", manifest_array, "unknown r0: unreadable(\"manifest.json\")"},
        {"a manifest that is not JSON", manifest_not_json, "unknown r0: unreadable(\"manifest.json\")"},
        {"no schema", manifest_no_schema, "field r3: unknownSchema(-1)"},
        {"a package id that is no identifier", manifest_bad_id, "Field r3: badIdentity(\"package id Field\")"},
        {"revision 0", manifest_zero_revision, "field r0: badIdentity(\"revision 0\")"},
        {"unknown manifest keys", manifest_extra, "field r3: unsupportedResource(\"unknown manifest keys [\\\"author\\\", \\\"zeta\\\"]\")"},
        {"a catalog that is no identifier", manifest_bad_catalog, "field r3: badIdentity(\"catalog\")"},
        {"a catalog that is not there", manifest_missing_catalog_file, "field r3: unreadable(\"nowhere.json\")"},
        {"a catalog of another schema", catalog_schema, "field r3: unknownSchema(-1)"},
        {"a catalog without its id", catalog_id, "field r3: badIdentity(\"catalog id none\")"},
        {"an unknown role", role_unknown, "field r3: unknownRole(\"venue.moat\")"},
        {"an empty resource name", role_empty_string, "field r3 prop.bat: emptyBinding"},
        {"a number for a binding", role_number, "field r3 prop.bat: emptyBinding"},
        {"a service binding with another key", role_service_extra,
         "field r3 display.phone: unsupportedResource(\"service binding {\\\"service\\\":\\\"phone.explorer\\\",\\\"version\\\":2}\")"},
        {"a service for another role", role_wrong_service, "field r3 performer.mascot: wrongGenerator(\"service baseline.flame\")"},
        {"a person role bound to a resource", role_person_resource,
         "field r3 spectator.teen: unsupportedResource(\"a person role needs variants\")"},
        {"variants for a single role", role_single_variants, "field r3 prop.bat: unsupportedResource(\"variants for a single role\")"},
        {"an incomplete variant", role_incomplete, "field r3 spectator.teen: unsupportedResource(\"incomplete variant\")"},
        {"a resource the catalog lacks", role_unresolved, "field r3 prop.bat: unresolvedReference(\"field-cricket-bat\")"},
        {"a variant's world the catalog lacks", role_variant_world, "field r3 spectator.teen [f-teen-band]: unresolvedReference(\"f-nobody\")"},
        {"a variant id that is no identifier", role_variant_bad_id, "field r3 spectator.teen: badIdentity(\"variant Teen\")"},
        {"a variant in two roles", role_variant_twice, "field r3 spectator.adult: duplicateID(\"f-teen-band\")"},
        {"a world that is no figure", role_variant_world_faces,
         "field r3 spectator.teen [f-teen-band]: wrongGenerator(\"world field-faces\")"},
        {"a close-up that is no portrait", role_variant_close_up,
         "field r3 spectator.teen [f-teen-band]: wrongGenerator(\"close-up field-faces\")"},
        {"expressions that are no face sheet", role_variant_expressions,
         "field r3 spectator.teen [f-teen-band]: wrongGenerator(\"expressions field-portrait\")"},
        {"a pose the variant does not map", role_drop_pose, "field r3 field.pitcher [f-pitcher]: missingPose(\"track\")"},
        {"a pose mapped to another kind", role_pose_to_other_kind, "field r3 spectator.teen [f-teen-band]: missingPose(\"request\")"},
        {"two pupil sizes", second_pupil, "field r3: outOfBounds(\"face sheets use 2 different pupil sizes\")"},
        {"a path out of the package", catalog_path_out, "field r3 [field-bun]: pathOutsideBundle(\"recipes/../x.json\")"},
        {"a catalog entry without an identifier", catalog_entry_without_id, "field r3: badIdentity(\"catalog entry without an identifier\")"},
        {"unknown entry keys", catalog_entry_extra,
         "field r3 [field-bun]: unsupportedResource(\"unknown entry keys [\\\"notes\\\", \\\"size\\\"]\")"},
        {"an entry without a path", catalog_entry_no_path, "field r3 [field-bun]: unreadable(\"no path\")"},
        {"an uppercase digest", catalog_upper_sha,
         "field r3 [field-bun]: badDigest(expected: \"CB5A3B8B643297021B5A726DCD456D6316528C44FCFC70EB952CFF6F42CB7071\", actual: \"not computed\")"},
        {"a short digest", catalog_short_sha, "field r3 [field-bun]: badDigest(expected: \"cb5a3b\", actual: \"not computed\")"},
        {"a fullwidth digest", catalog_fullwidth_sha, NULL},
        {"no provenance record", catalog_no_provenance, "field r3 [field-bun]: unsupportedResource(\"no provenance record\")"},
        {"uses and a fallback the catalog lacks", catalog_dangling, "field r3 [field-bun]: unresolvedReference(\"field-nothing\")"},
        {"uses and a fallback the catalog lacks, the fallback", catalog_dangling, "field r3 [field-bun]: unresolvedReference(\"field-gone\")"},
        {"a variant id too long", role_variant_long_id, "field r3 spectator.teen: badIdentity(\"variant aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\")"},
        {"a role key with an apostrophe and a control character", role_odd_key, "field r3: unknownRole(\"it\\'s\\u{1B}\")"},
        {"a fallback to itself", catalog_self_fallback, "field r3 [field-bun]: cyclicReference([\"field-bun\"])"},
        {"a recipe that is not JSON", recipe_unreadable, "field r3 [field-bun]: unreadable(\"recipes/field-bun.json\")"},
        {"a recipe file that is missing", recipe_missing_file, "field r3 [field-bun]: unreadable(\"recipes/field-bun.json\")"},
        {"a colour out of range", recipe_colour_out, "field r3 [field-bun]: outOfBounds(\"colour bun is not three channels in 0...1\")"},
    };
    bool seen[SC_SKIN_REASONS] = {false};
    for (size_t i = 0; i < sizeof defects / sizeof defects[0]; i++) {
        pkg copy = pkg_clone(&base);
        defects[i].make(&copy);
        sc_skin_rejection r;
        sc_skin *skin = sc_skin_validate(&copy.files, &sc_skin_budget_phone, &r);
        bool found = false;
        char text[1024];
        for (int k = 0; k < r.count; k++) {
            sc_skin_issue_describe(&r.issues[k], text, sizeof text);
            seen[r.issues[k].reason] = true;
            found = found || (defects[i].issue && strcmp(text, defects[i].issue) == 0);
        }
        if (!defects[i].issue) {
            // The fullwidth digest: compared, so its actual is the file's.
            found = r.count > 0 && r.issues[0].reason == SC_SKIN_BAD_DIGEST && r.issues[0].actual && strlen(r.issues[0].actual) == 64 &&
                    strcmp(r.issues[0].actual, "not computed") != 0;
        }
        char *d = sc_skin_rejection_describe(&r);
        CHECK(!skin && found, "%s: %s; got %.700s", defects[i].name, defects[i].issue ? defects[i].issue : "badDigest, compared", d);
        free(d);
        sc_skin_free(skin);
        sc_skin_rejection_free(&r);
        pkg_free(&copy);
    }
    // Exact counts where a slip would add issues the cases above allow: an unknown entry key keeps its entry, an empty
    // binding is no missing role besides, a cycle seen twice from one walk is reported once, and a catalog that is not
    // there is unreadable once (the read says so; the catalog's own check does not repeat it).
    const struct {
        const char *name;
        void (*make)(pkg *p);
        int count;
    } counted[] = {{"unknown entry keys", catalog_entry_extra, 1}, {"an empty resource name", role_empty_string, 1},
                   {"a cycle seen twice", catalog_double_cycle, 1}, {"a catalog that is not there", manifest_missing_catalog_file, 1}};
    for (int i = 0; i < (int)(sizeof counted / sizeof counted[0]); i++) {
        pkg copy = pkg_clone(&base);
        counted[i].make(&copy);
        sc_skin_rejection rc;
        sc_skin *sk = sc_skin_validate(&copy.files, &sc_skin_budget_phone, &rc);
        char *dc = sc_skin_rejection_describe(&rc);
        CHECK(!sk && rc.count == counted[i].count, "%s: %d issue(s): %.400s", counted[i].name, counted[i].count, dc);
        free(dc);
        sc_skin_free(sk);
        sc_skin_rejection_free(&rc);
        pkg_free(&copy);
    }
    // Two issues in full: SkinRejection joins them with "; ", in the roles' order.
    pkg two = pkg_clone(&base);
    pkg_edit_roles(&two, remove_role, "prop.bat");
    pkg_edit_roles(&two, remove_role, "prop.glove");
    char joined[512];
    rejected_with(&two.files, SC_SKIN_MISSING_ROLE, NULL, joined, sizeof joined);
    CHECK(strcmp(joined, "field r3 rejected: field r3 prop.glove: missingRole; field r3 prop.bat: missingRole") == 0, "%s", joined);
    pkg_free(&two);

    // The budgets: a package, a resource and the instances, each over a tier made for it.
    sc_skin_budget tiny = sc_skin_budget_phone;
    tiny.max_package_bytes = 80000;
    sc_skin_rejection r;
    sc_skin *skin = sc_skin_validate(&base.files, &tiny, &r);
    char text[512] = "";
    if (r.count) {
        sc_skin_issue_describe(&r.issues[r.count - 1], text, sizeof text);
    }
    CHECK(!skin && strcmp(text, "field r3: overBudget(\"package 84289 bytes exceeds 80000\")") == 0, "the package over its tier: %s", text);
    sc_skin_rejection_free(&r);
    tiny = sc_skin_budget_phone;
    tiny.max_instances = 2887;
    skin = sc_skin_validate(&base.files, &tiny, &r);
    text[0] = 0;
    if (r.count) {
        sc_skin_issue_describe(&r.issues[0], text, sizeof text);
    }
    CHECK(!skin && r.count == 1 && strcmp(text, "field r3: overBudget(\"about 2888 instances exceeds 2887\")") == 0, "the instances: %s", text);
    sc_skin_rejection_free(&r);
    tiny = sc_skin_budget_phone;
    tiny.max_resource_bytes = 1000;
    skin = sc_skin_validate(&base.files, &tiny, &r);
    CHECK(!skin && sc_skin_rejection_has(&r, SC_SKIN_OVER_BUDGET) && strstr(r.issues[0].text, " bytes exceeds 1000"),
          "a resource over its tier: %s", r.count ? r.issues[0].text : "");
    sc_skin_rejection_free(&r);
    for (int k = 0; k < SC_SKIN_REASONS; k++) {
        CHECK(seen[k] || k == SC_SKIN_OVER_BUDGET || k == SC_SKIN_MISSING_ROLE || k == SC_SKIN_EMPTY_BINDING || k == SC_SKIN_DUPLICATE_ID ||
                  k == SC_SKIN_MISSING_ANCHOR || k == SC_SKIN_MISSING_EXPRESSION,
              "%s is raised by some defect", sc_skin_reason_names[k]);
    }
    // SkinValidator.estimateInstances, from the Swift's own numbers: every person, five articulated people, three
    // deliveries, residue on every interactive figure and the venue, with the seat's companions.
    const char *lines[] = {"        let venue = 1200", "        let articulated = 5 * 40", "        let deliveries = 3 * 16",
                           "        let residue = 192 * ResidueBook.maximumMarksPerFigure",
                           "        return 192 + companions + articulated + deliveries + residue + venue"};
    int found = 0;
    for (int i = 0; i < 5; i++) {
        found += swift_occurrences(VALIDATOR_FILE, lines[i]) == 1;
    }
    skin = sc_skin_validate(&base.files, &sc_skin_budget_phone, NULL);
    const sc_skin_recipe *seat = skin ? sc_skin_recipe_for(skin, SC_SKIN_ROLE_VENUE_SEAT) : NULL;
    int64_t companions = 0;
    if (seat) {
        sc_skin_json_int(sc_json_get(seat->parameters, "count"), &companions);
    }
    CHECK(found == 5 && skin && companions > 0 && skin->estimated_instances == 192 + companions + 5 * 40 + 3 * 16 + 192 * SC_RESIDUE_MAX_MARKS + 1200,
          "the estimate is the Swift's sum (%d lines found): %lld", found, skin ? (long long)skin->estimated_instances : -1LL);
    sc_skin_free(skin);
    pkg_free(&base);
}

static void spare_garden(sc_json *resources, void *c) {
    const char *const *info = c;  // spare id, path, digest
    sc_json *e = sc_json_object();
    sc_json_set(e, "id", sc_json_string(info[0]));
    sc_json_set(e, "kind", sc_json_string("recipe"));
    sc_json_set(e, "path", sc_json_string(info[1]));
    sc_json_set(e, "sha256", sc_json_string(info[2]));
    sc_json_set(e, "provenance", sc_json_string("CB-TEST-CATALOG"));
    sc_json_set(e, "uses", sc_json_array());
    sc_json_append(resources, e);
    // Reorder every declaration.
    for (int i = 0, j = resources->count - 1; i < j; i++, j--) {
        sc_json *t = resources->items[i];
        resources->items[i] = resources->items[j];
        resources->items[j] = t;
    }
}

static void check_catalog_order(void) {
    // RevisionThreeReleaseTests: an unused decorative recipe and a reordered catalog keep every assignment, and the
    // approved identifier still names the shipped bytes.
    for (int which = 0; which < SC_SKIN_BUNDLED; which++) {
        const char *id = sc_skin_pins[which].id;
        pkg base;
        if (!pkg_copy(id, &base)) {
            CHECK(false, "%s copies", id);
            continue;
        }
        sc_skin *accepted = sc_skin_validate(&base.files, &sc_skin_budget_phone, NULL);
        sc_json *m = pkg_json(&base, "manifest.json");
        const sc_json *garden = sc_json_get(sc_json_get(m, "roles"), "venue.garden");
        const char *garden_path = garden ? pkg_path_of(&base, garden->string) : NULL;
        size_t size = 0;
        unsigned char *bytes = garden_path ? sc_skin_source_read(&base.files, garden_path, &size) : NULL;
        char spare[96], path[160], digest[65];
        snprintf(spare, sizeof spare, "%s-spare-garden", id);
        snprintf(path, sizeof path, "recipes/%s.json", spare);
        pkg candidate = pkg_clone(&base);
        if (bytes) {
            sc_skin_memory_put(&candidate.files, path, bytes, size);
            sc_sha256_hex(bytes, size, digest);
            const char *info[] = {spare, path, digest};
            pkg_edit_catalog(&candidate, spare_garden, (void *)info);
        }
        free(bytes);
        sc_json_free(m);
        sc_skin *resolved = sc_skin_validate(&candidate.files, &sc_skin_budget_phone, NULL);
        CHECK(accepted && resolved, "%s and its reordered copy validate", id);
        if (accepted && resolved) {
            bool people = true, recipes = true;
            for (int r = 0; r < SC_SKIN_ROLES; r++) {
                people = people && accepted->people_count[r] == resolved->people_count[r];
                for (int v = 0; people && v < accepted->people_count[r]; v++) {
                    people = sc_skin_person_equal(&accepted->people[r][v], &resolved->people[r][v]);
                }
                recipes = recipes && accepted->has_recipe[r] == resolved->has_recipe[r] &&
                          (!accepted->has_recipe[r] || sc_skin_recipe_equal(&accepted->recipes[r], &resolved->recipes[r]));
            }
            CHECK(people, "%s: the same variants in the same selection order", id);
            CHECK(recipes, "%s: the same recipe for every role", id);
            const char *record = sc_skin_provenance_of(resolved, spare);
            CHECK(record && strcmp(record, "CB-TEST-CATALOG") == 0 && strcmp(resolved->digest, accepted->digest) != 0,
                  "%s: the spare's provenance is kept and the digest moves", id);
            int same_picks = 0, picks = 0;
            for (int r = 0; r < 4; r++) {
                for (int i = 0; i < 192; i++, picks++) {
                    const sc_skin_person *a = sc_skin_variant(accepted, sc_skin_spectator_roles[r], 0x5eed, i, "interactive");
                    const sc_skin_person *b = sc_skin_variant(resolved, sc_skin_spectator_roles[r], 0x5eed, i, "interactive");
                    same_picks += a && b && strcmp(a->id, b->id) == 0;
                }
            }
            CHECK(same_picks == picks, "%s: every seat picks the same variant (%d of %d)", id, same_picks, picks);
        }
        sc_skin_rejection rejection;
        sc_skin *staged = sc_skin_stage(skins(), id, &sc_skin_budget_phone, &candidate.files, &rejection);
        CHECK(!staged && sc_skin_rejection_has(&rejection, SC_SKIN_BAD_DIGEST), "%s: a changed package needs a revision of its own", id);
        sc_skin_free(staged);
        sc_skin_rejection_free(&rejection);
        sc_skin_free(accepted);
        sc_skin_free(resolved);
        pkg_free(&candidate);
        pkg_free(&base);
    }
}

// MARK: skin-library

typedef struct lookup_log {
    const pkg *shapes, *field;
    char asked[8][16];
    int count;
} lookup_log;

static const sc_skin_source *lookup(void *context, const char *id) {
    lookup_log *log = context;
    if (log->count < 8) {
        snprintf(log->asked[log->count++], 16, "%s", id);
    }
    if (strcmp(id, "shapes") == 0) {
        return log->shapes ? &log->shapes->files : NULL;
    }
    if (strcmp(id, "field") == 0) {
        return log->field ? &log->field->files : NULL;
    }
    return NULL;
}

static void single_signal(sc_json *p, void *c) {
    (void)c;
    sc_json_set(p, "signals", strings(1, (const char *const[]){"happy"}));
}

static void white_bun(sc_json *p, void *c) {
    (void)c;
    sc_json *colors = sc_json_object(), *white = sc_json_array();
    for (int i = 0; i < 3; i++) {
        sc_json_append(white, sc_json_int(1));
    }
    sc_json_set(colors, "bun", white);
    sc_json_set(p, "colors", colors);
}

static void check_library(void) {
    // SkinPins against SkinPins.swift, and SkinLibrary's ids, revisions and names.
    for (int i = 0; i < SC_SKIN_BUNDLED; i++) {
        char pinned[65];
        CHECK(swift_package_pin(sc_skin_pins[i].id, pinned) && strcmp(pinned, sc_skin_pins[i].digest) == 0, "%s's pin is SkinPins.swift's",
              sc_skin_pins[i].id);
        char line[96];
        snprintf(line, sizeof line, "        \"%s\": (%d, SkinPins.%s),", sc_skin_pins[i].id, sc_skin_pins[i].revision, sc_skin_pins[i].id);
        CHECK(swift_occurrences(LIBRARY_FILE, line) == 1, "SkinLibrary.pinned holds %s", line + 8);
        CHECK(sc_skin_pin_for(sc_skin_pins[i].id) == &sc_skin_pins[i], "the pin for %s", sc_skin_pins[i].id);
    }
    CHECK(strcmp(sc_skin_pins[0].id, sc_skin_pins[1].id) < 0 && !sc_skin_pin_for("tiny") && !sc_skin_pin_for(NULL),
          "SkinLibrary.ids are sorted, and only they are pinned");
    CHECK(strcmp(sc_skin_display_name("field"), "Field") == 0 && strcmp(sc_skin_display_name("shapes"), "Shapes") == 0 &&
              strcmp(sc_skin_display_name("tiny"), "tiny") == 0,
          "SkinLibrary.displayName");
    CHECK(swift_occurrences(LIBRARY_FILE, "    static let defaultID = \"" SC_SKIN_DEFAULT_ID "\"") == 1, "SkinLibrary.defaultID is field");
    sc_skin_source s;
    CHECK(!sc_skin_bundled(skins(), "tiny", &s) && !sc_skin_bundled(NULL, "field", &s), "only a pinned id in a root is bundled");
    sc_skin_rejection r;
    sc_skin *skin = sc_skin_stage(skins(), "tiny", &sc_skin_budget_phone, NULL, &r);
    char *d = sc_skin_rejection_describe(&r);
    CHECK(!skin && strcmp(d, "tiny r0 rejected: tiny r0: unreadable(\"no bundled package tiny\")") == 0, "%s", d);
    free(d);
    sc_skin_rejection_free(&r);

    pkg field, shapes;
    if (!pkg_copy("field", &field) || !pkg_copy("shapes", &shapes)) {
        CHECK(false, "the packages copy");
        return;
    }
    // A package staged under another id: its own identity, refused.
    skin = sc_skin_stage(skins(), "shapes", &sc_skin_budget_phone, &field.files, &r);
    d = sc_skin_rejection_describe(&r);
    CHECK(!skin && strcmp(d, "field r3 rejected: field r3: badIdentity(\"package field staged as shapes\")") == 0, "%s", d);
    free(d);
    sc_skin_rejection_free(&r);

    // SkinTests.shapesStartsWithFieldArtUnavailable (E01: a test bundle that holds only the Shapes package).
    lookup_log log = {&shapes, NULL, {{0}}, 0};
    sc_skin_staging staged;
    sc_skin_stage_with_fallback(skins(), "shapes", &sc_skin_budget_phone, lookup, &log, &staged);
    CHECK(staged.skin && strcmp(staged.skin->id, "shapes") == 0 && staged.failure_count == 0 && !sc_skin_staging_fell_back(&staged),
          "Shapes stages on its own");
    CHECK(log.count == 1 && strcmp(log.asked[0], "shapes") == 0, "Field was never consulted");
    sc_skin_staging_free(&staged);

    // SkinTests.aFailedChoiceFallsBackToFieldAndAFailedFieldStopsAtRecovery
    pkg broken = pkg_clone(&shapes);
    pkg_edit_recipe(&broken, "shapes-faces", single_signal, NULL);
    log = (lookup_log){&broken, &field, {{0}}, 0};
    sc_skin_stage_with_fallback(skins(), "shapes", &sc_skin_budget_phone, lookup, &log, &staged);
    bool child = false;
    for (int i = 0; staged.failure_count > 0 && i < staged.failures[0].count; i++) {
        child = child || staged.failures[0].issues[i].role == SC_SKIN_ROLE_SPECTATOR_CHILD;
    }
    CHECK(staged.skin && strcmp(staged.skin->id, "field") == 0 && sc_skin_staging_fell_back(&staged) && staged.failure_count == 1 &&
              strcmp(staged.failures[0].package, "shapes") == 0 && staged.failures[0].revision == 1 && child,
          "a failed choice falls back to Field, reporting the choice's package, revision and roles");
    sc_skin_staging_free(&staged);
    pkg broken_field = pkg_clone(&field);
    pkg_edit_roles(&broken_field, remove_role, "venue.board");
    log = (lookup_log){&broken, &broken_field, {{0}}, 0};
    sc_skin_stage_with_fallback(skins(), "shapes", &sc_skin_budget_phone, lookup, &log, &staged);
    CHECK(!staged.skin && staged.failure_count == 2 && strcmp(staged.failures[0].package, "shapes") == 0 &&
              strcmp(staged.failures[1].package, "field") == 0 && !sc_skin_staging_fell_back(&staged),
          "a failed Field stops at recovery, with both rejections");
    sc_skin_staging_free(&staged);
    // The same id and revision may never carry different contents, even when the contents are valid.
    pkg renamed = pkg_clone(&field);
    pkg_edit_recipe(&renamed, "field-bun", white_bun, NULL);
    CHECK(validates(&renamed.files), "a valid change validates");
    skin = sc_skin_stage(skins(), "field", &sc_skin_budget_phone, &renamed.files, &r);
    CHECK(!skin && sc_skin_rejection_has(&r, SC_SKIN_BAD_DIGEST) && r.count == 1 && strcmp(r.issues[0].expected, sc_skin_pins[0].digest) == 0,
          "but not as the pinned revision");
    sc_skin_rejection_free(&r);
    // A new revision of a bundled package is the author's: the pin is for the revision it names.
    sc_json *m = pkg_json(&renamed, "manifest.json");
    sc_json_set(m, "revision", sc_json_int(4));
    pkg_write(&renamed, "manifest.json", m);
    sc_json_free(m);
    skin = sc_skin_stage(skins(), "field", &sc_skin_budget_phone, &renamed.files, &r);
    CHECK(skin && skin->revision == 4, "a new revision stages");
    sc_skin_free(skin);
    sc_skin_rejection_free(&r);
    // Asking for Field, a failure is final: there is nothing else to fall back to.
    log = (lookup_log){NULL, &broken_field, {{0}}, 0};
    sc_skin_stage_with_fallback(skins(), "field", &sc_skin_budget_phone, lookup, &log, &staged);
    CHECK(!staged.skin && staged.failure_count == 1 && log.count == 1, "Field asked for and failed is not asked twice");
    sc_skin_staging_free(&staged);
    // A missing package is a rejection of its own.
    log = (lookup_log){NULL, &field, {{0}}, 0};
    sc_skin_stage_with_fallback(skins(), "shapes", &sc_skin_budget_phone, lookup, &log, &staged);
    d = staged.failure_count ? sc_skin_rejection_describe(&staged.failures[0]) : NULL;
    CHECK(staged.skin && sc_skin_staging_fell_back(&staged) && d && strcmp(d, "shapes r0 rejected: shapes r0: unreadable(\"no package shapes\")") == 0,
          "a missing choice falls back: %s", d ? d : "");
    free(d);
    sc_skin_staging_free(&staged);
    // With no lookup, the bundled packages.
    sc_skin_stage_with_fallback(skins(), "shapes", &sc_skin_budget_desktop, NULL, NULL, &staged);
    CHECK(staged.skin && strcmp(staged.skin->id, "shapes") == 0 && strcmp(staged.requested, "shapes") == 0, "the bundled Shapes stages");
    sc_skin_staging_free(&staged);
    pkg_free(&renamed);
    pkg_free(&broken_field);
    pkg_free(&broken);

    // ResolvedSkin.variant against the 3b cast: the same variants in the same order for every person role, and the
    // same pick for every instance, seed and namespace.
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *cast = test_cast_package(which);
        skin = sc_skin_stage(skins(), sc_skin_pins[which].id, &sc_skin_budget_phone, NULL, NULL);
        if (!cast || !skin) {
            CHECK(false, "%s's cast and skin load", sc_skin_pins[which].id);
            sc_skin_free(skin);
            continue;
        }
        int same_order = 0, picks = 0, same = 0;
        const int64_t seeds[] = {1, 2, 0x5eed, 2147483647};
        const char *spaces[] = {"interactive", "companion", "field"};
        for (int cr = 0; cr < SC_CAST_ROLES; cr++) {
            int role = sc_skin_role_named(sc_cast_role_names[cr]);
            bool order = role >= 0 && skin->people_count[role] == cast->count[cr];
            for (int v = 0; order && v < cast->count[cr]; v++) {
                order = strcmp(skin->people[role][v].id, cast->people[cr][v].variant) == 0;
            }
            same_order += order;
            for (int k = 0; role >= 0 && k < 4; k++) {
                for (int n = 0; n < 3; n++) {
                    for (int i = 0; i < 64; i++, picks++) {
                        const sc_skin_person *p = sc_skin_variant(skin, (sc_skin_role)role, seeds[k], i, spaces[n]);
                        int c = sc_cast_variant(cast, cr, seeds[k], i, spaces[n]);
                        same += p && c >= 0 && strcmp(p->id, cast->people[cr][c].variant) == 0;
                    }
                }
            }
        }
        CHECK(same_order == SC_CAST_ROLES, "%s: the skin's variants are the cast's, role by role, in order (%d of %d roles)", skin->id,
              same_order, SC_CAST_ROLES);
        CHECK(picks > 0 && same == picks, "%s: ResolvedSkin.variant picks what the cast does (%d of %d)", skin->id, same, picks);
        CHECK(sc_skin_variant(skin, SC_SKIN_ROLE_PROP_BAT, 1, 0, "interactive") == NULL, "a role without people picks none");
        sc_skin_free(skin);
    }
    pkg_free(&field);
    pkg_free(&shapes);
}

// MARK: Pins

static void check_pins(void) {
    const swift_pin pins[] = {
        {ROLE_FILE, "enum SkinRole:", "32b0d9769535d446dc6d18c4ad1e877aea58b100bc732878e9a026e0363f08fb"},
        {ROLE_FILE, "enum FigurePoseKind:", "a4b5e358f686ca1e687b5bea524a6dcd71f32719ad166f306bdc85a36eac17ba"},
        {ROLE_FILE, "enum FigureAnchorKind:", "e1f8c6209ea9bee87679e69778fdf98627d5075cba5039c8e69199606bad0b3d"},
        {ROLE_FILE, "enum FaceSignal:", "ed18b77d19b8cc87d389be14bb28dbf62f8f5c4aed696618ae7f5612f562a256"},
        {ROLE_FILE, "enum SkinService:", "d964f65891ae862b31b36ed13f1b95c8ba79fcc64b1ddcf1a72cf773f6b6ce40"},
        {RECIPE_FILE, "enum SkinStyle:", "547d47e3471f3fbde5465eecd534539c02cf74f68551071f0681cc7665fdeb51"},
        {RECIPE_FILE, "enum SkinGenerator:", "f715a43f7e404c644c9dfe11b75446fdd451e57026dac16e3b29eee980a2ec52"},
        {RECIPE_FILE, "struct SkinRecipe:", "8ab05a21ed1db3ca3d80bd3cb52758b73c1b273448f3206b80bff0147fda951d"},
        {PACKAGE_FILE, "enum JSONValue:", "1f8c06e60d9a1ea2e39cbc0501b2954a689d918e61d5a08598f99f4335c51417"},
        {PACKAGE_FILE, "extension JSONValue: Decodable {", "e961d5902bc2c88edea14a2c567e635c6300a2174d3bcf1834973c60f7a30982"},
        {PACKAGE_FILE, "struct SkinVariant:", "296835f9935a4bfd4aa5ae03c0ddb7ddbd228bb7d1e3f7e6ffe52ed94b74c83a"},
        {PACKAGE_FILE, "enum SkinBinding:", "03a59f267561e5bf4f0c28c639f359680832d904c5ee110236aa259d43cf2871"},
        {PACKAGE_FILE, "struct SkinManifest:", "ad94e528bf83733d1e68732fc2e79db3b941d881e9cb80cf2b465651073aec25"},
        {PACKAGE_FILE, "struct SkinCatalogEntry:", "aa6bc490649580d2c1170272dce63f6f3924ee9316a7cb57d62c739f7b06f277"},
        {PACKAGE_FILE, "struct SkinCatalog:", "c607ec65160ef0d4831fbf94c554564cb83c77f483701c58236c7606c001424b"},
        {PACKAGE_FILE, "protocol SkinFileSource {", "f998cfe5ad1180477cc1a37150a5ea1e8fb045e7ec0bb5165af581136b87660f"},
        {PACKAGE_FILE, "enum SkinPath {", "1e8faae935fec149944394e595ebad8ef4d263c4b4db56664f9c7e92b3041791"},
        {PACKAGE_FILE, "struct SkinDirectory:", "d2f2a77bd062d4506fe84fdeaee301d45384cb09363ac771f4097dc219b82e1a"},
        {PACKAGE_FILE, "struct SkinMemory:", "a7f5fdf6953bb2650134c7d614b13c71d343ddbb66f102e354ecb0492d264dba"},
        {VALIDATOR_FILE, "struct SkinIssue:", "1f536d5ec77cd41d0de186396fa8e342397c97f7abe9c5e602e1d931b23e564a"},
        {VALIDATOR_FILE, "struct SkinBudget:", "a58a424b11b0148edc01040e6e068ff98440da74292bdeea2bb43bf01ddbef1b"},
        {VALIDATOR_FILE, "struct PersonVariant:", "84a656a5fd0961e8ea8194a34398aed9c761364a4f904502523e61c88bcf09cb"},
        {VALIDATOR_FILE, "struct ResolvedSkin:", "0a9d1d798d5c7ae441cac36baaa11a86bc3e3b729d1a938ab859a6516ae265c5"},
        {VALIDATOR_FILE, "enum SkinValidator {", "ab665883e4c0212fe112746b5c9860872806c9f1e1981cdb63141aeaa47102f5"},
        {VALIDATOR_FILE, "struct SkinResolution {", "5d34c4b020dc2fc0d0b5966eba0933d59623a6be0bf3a70f969b96309c03102e"},
        {VALIDATOR_FILE, "struct SkinRejection:", "27cef01d73aa8f1492413d2a6016575e76d018328814aa518f7a4f3ad2d796e2"},
        {LIBRARY_FILE, "enum SkinLibrary {", "65d8ffeaffb4fef9bc2cfe7b8848694821cbb7cb97fecf405450a3db7feca76b"},
        {LIBRARY_FILE, "struct SkinStaging:", "a1108cfa343fb54c3d468f29d24dfc92e0a39e2114b06dd024f36e7c5dbb7f4a"},
        {BUILD_FILE, "struct FigureBuild:", "0b0546ee5a5ab296434b1a85a416dec69126b4972f21229aa461818d0f32cb24"},
        {BUILD_FILE, "enum HairStyle:", "a07e8329c9b3c2b75004cda9ece1815e9af1f5b2f8790346ad76a8e8de620191"},
        {BUILD_FILE, "enum Sleeves:", "779238ed1fa062ddb4cf5c70ee057c451ab81b79755bcfbf7215902d987bd5df"},
        {BUILD_FILE, "enum Legwear:", "4db67bf96a03b5f6b8e8d961a1451fddb830b8e054e93b980a373c799681fd5c"},
        {BUILD_FILE, "enum Accessory:", "ffdad22d1cc9eb21a3a4c0fdbbbc928e414163be092aacd8a10f48fbb18125da"},
        {BUILD_FILE, "enum TorsoPattern:", "fff9a22ef92f97660025c20d2840c513053f21023c24bce1dc63418c446ead2b"},
        {BUILD_FILE, "struct FigureLook:", "bedba0601f9fb22bfd5d364e7849e316c5c86943896cce8907e493b78b384b7b"},
        {BUILD_FILE, "struct FigureRecipe:", "c431cba5dfc635dfbdc605e5c627dbd2976c23744430ea93df9deffbd805f766"},
        {BUILD_FILE, "struct FaceSheet:", "429f11a0dd313a121cee5987f8abb553bd6ca8d1f0a83eb55c86da91f355e661"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    // The budgets, from the port's own numbers.
    const sc_skin_budget *tiers[] = {&sc_skin_budget_phone, &sc_skin_budget_tablet, &sc_skin_budget_desktop};
    for (int t = 0; t < 3; t++) {
        char line[256];
        snprintf(line, sizeof line,
                 "    static let %s = SkinBudget(tier: \"%s\", maxPackageBytes: %lld << 20, maxResourceBytes: %lld << 10, maxTextureBytes: %lld, "
                 "maxInstances: %lld)",
                 tiers[t]->tier, tiers[t]->tier, (long long)(tiers[t]->max_package_bytes >> 20), (long long)(tiers[t]->max_resource_bytes >> 10),
                 (long long)tiers[t]->max_texture_bytes, (long long)tiers[t]->max_instances);
        CHECK(swift_occurrences(VALIDATOR_FILE, line) == 1 && (tiers[t]->max_package_bytes & ((1 << 20) - 1)) == 0 &&
                  (tiers[t]->max_resource_bytes & ((1 << 10) - 1)) == 0,
              "SkinBudget.%s is the port's: %s", tiers[t]->tier, line);
    }
    CHECK(swift_occurrences(VALIDATOR_FILE, "    static let manifestFile = \"" SC_SKIN_MANIFEST "\"") == 1, "SkinValidator.manifestFile");
    CHECK(swift_occurrences(PACKAGE_FILE, "    static let schema = 1") == 2 && swift_occurrences(PACKAGE_FILE, "guard !path.isEmpty, path.count <= 160,") == 1 &&
              swift_occurrences(VALIDATOR_FILE, "return !s.isEmpty && s.count <= 64 && s.allSatisfy { allowed.contains($0) }") == 1,
          "the schemas, and the path's and identifier's lengths");
    const literal_pair pairs[] = {
        {BUILD_FILE, "struct FaceSheet:", PORT_FILE, "bool sc_skin_face_read("},
    };
    swift_literal_parity(pairs, 1);
}

void test_skin_roles(void) { check_roles(); }

void test_skin_recipes(void) {
    check_recipe_parse();
    check_figures();
}

void test_skin_json(void) { check_json(); }

void test_skin_validator(void) {
    check_sha256_vectors();
    check_bundled_resolve();
    check_defective();
    check_reasons();
    check_catalog_order();
}

void test_skin_library(void) {
    check_library();
    check_pins();
}

// The package a ride shows, and the one the next game will (see stadium/appearance.h): StadiumSession's skin state
// and SkinLibrary's staging, for baked packages, and SkinPreference.

#include "stadium/appearance.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(_WIN32)
#include <direct.h>
#define make_folder(path) _mkdir(path)
#else
#define make_folder(path) mkdir(path, 0755)
#endif

#include "stadium/glb.h"
#include "stadium/json.h"

// MARK: Staging a baked package

void sc_appearance_package_free(sc_appearance_package *p) { free(p); }

/// A file's bytes, or NULL.
static unsigned char *read_all(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    unsigned char *bytes = NULL;
    size_t n = 0, cap = 0;
    for (;;) {
        if (n == cap) {
            cap = cap ? cap * 2 : 1 << 16;
            unsigned char *more = realloc(bytes, cap);
            if (!more) {
                free(bytes);
                fclose(f);
                return NULL;
            }
            bytes = more;
        }
        size_t got = fread(bytes + n, 1, cap - n, f);
        n += got;
        if (got == 0) {
            break;
        }
    }
    bool failed = ferror(f) != 0;
    fclose(f);
    if (failed) {
        free(bytes);
        return NULL;
    }
    *size = n;
    return bytes;
}

static const char *string_of(const sc_json *object, const char *key) {
    const sc_json *v = object && object->type == SC_JSON_OBJECT ? sc_json_get(object, key) : NULL;
    return v && v->type == SC_JSON_STRING ? v->string : NULL;
}

/// The files a bake recorded, each against its record: present, of its size and SHA-256.
static void check_files(const sc_json *assets, const char *dir, const char *id, int64_t revision, sc_skin_rejection *r) {
    for (int i = 0; i < assets->count; i++) {
        const sc_json *entry = assets->items[i];
        const char *name = assets->keys[i], *file = string_of(entry, "file"), *sha256 = string_of(entry, "sha256");
        const sc_json *bytes = entry && entry->type == SC_JSON_OBJECT ? sc_json_get(entry, "bytes") : NULL;
        if (!file || !sha256 || !bytes || !bytes->is_integer || strchr(file, '/') || strcmp(file, "..") == 0) {
            sc_skin_rejection_add(r, id, revision, SC_SKIN_UNREADABLE, name, SC_APPEARANCE_MANIFEST, NULL, NULL);
            continue;
        }
        char path[1200];
        snprintf(path, sizeof path, "%s/%s", dir, file);
        size_t size = 0;
        unsigned char *data = read_all(path, &size);
        if (!data) {
            sc_skin_rejection_add(r, id, revision, SC_SKIN_UNREADABLE, name, file, NULL, NULL);
            continue;
        }
        char actual[65];
        sc_sha256_hex(data, size, actual);
        free(data);
        if ((int64_t)size != bytes->integer || strcmp(actual, sha256) != 0) {
            sc_skin_rejection_add(r, id, revision, SC_SKIN_BAD_DIGEST, name, NULL, sha256, actual);
        }
    }
}

/// SkinLibrary.stage's verdict on a baked package, its issues added to r.
static sc_appearance_package *stage(const char *root, const char *id, sc_skin_rejection *r) {
    char message[256];
    if (!sc_skin_pin_for(id)) {
        snprintf(message, sizeof message, "no bundled package %s", id);
        sc_skin_rejection_add(r, id, 0, SC_SKIN_UNREADABLE, NULL, message, NULL, NULL);
        return NULL;
    }
    sc_appearance_package *p = calloc(1, sizeof *p);
    if (!p) {
        sc_skin_rejection_add(r, id, 0, SC_SKIN_UNREADABLE, NULL, "no memory", NULL, NULL);
        return NULL;
    }
    // A folder of packages that is not named, or whose name does not fit, has no manifest to read.
    if (!root || !root[0] || snprintf(p->dir, sizeof p->dir, "%s/%s", root, id) >= (int)sizeof p->dir) {
        sc_skin_rejection_add(r, id, 0, SC_SKIN_UNREADABLE, NULL, SC_APPEARANCE_MANIFEST, NULL, NULL);
        free(p);
        return NULL;
    }
    char path[1200], error[1400];
    snprintf(path, sizeof path, "%s/%s", p->dir, SC_APPEARANCE_MANIFEST);
    sc_json *manifest = sc_json_read_file(path, error, sizeof error);
    const sc_json *package = manifest && manifest->type == SC_JSON_OBJECT ? sc_json_get(manifest, "package") : NULL;
    const sc_json *assets = manifest && manifest->type == SC_JSON_OBJECT ? sc_json_get(manifest, "assets") : NULL;
    const char *staged = string_of(package, "id"), *digest = string_of(package, "digest");
    const sc_json *revision = package && package->type == SC_JSON_OBJECT ? sc_json_get(package, "revision") : NULL;
    if (!staged || !digest || strlen(staged) >= sizeof p->id || strlen(digest) >= sizeof p->digest || !revision || !revision->is_integer || !assets ||
        assets->type != SC_JSON_OBJECT) {
        sc_skin_rejection_add(r, id, 0, SC_SKIN_UNREADABLE, NULL, SC_APPEARANCE_MANIFEST, NULL, NULL);
        sc_json_free(manifest);
        free(p);
        return NULL;
    }
    snprintf(p->id, sizeof p->id, "%s", staged);
    snprintf(p->digest, sizeof p->digest, "%s", digest);
    p->revision = revision->integer;
    // What the validator would say of the package: every file of the bake, and the cast it recorded.
    check_files(assets, p->dir, p->id, p->revision, r);
    sc_json_free(manifest);
    if (!sc_cast_package_read(p->dir, &p->cast, error, sizeof error)) {
        // The file and what is wrong with it, without the folder, so that a rejection reads the same wherever the
        // packages are.
        size_t folder = strlen(p->dir);
        const char *reason = strncmp(error, p->dir, folder) == 0 && error[folder] == '/' ? error + folder + 1 : error;
        sc_skin_rejection_add(r, p->id, p->revision, SC_SKIN_UNREADABLE, NULL, reason, NULL, NULL);
    }
    if (r->count > 0) {
        free(p);
        return NULL;
    }
    if (strcmp(p->id, id) != 0) {
        snprintf(message, sizeof message, "package %s staged as %s", p->id, id);
        sc_skin_rejection_add(r, p->id, p->revision, SC_SKIN_BAD_IDENTITY, NULL, message, NULL, NULL);
        free(p);
        return NULL;
    }
    const sc_skin_pin *pin = sc_skin_pin_for(p->id);
    if (pin && pin->revision == p->revision && strcmp(pin->digest, p->digest) != 0) {
        sc_skin_rejection_add(r, p->id, p->revision, SC_SKIN_BAD_DIGEST, NULL, NULL, pin->digest, p->digest);
        free(p);
        return NULL;
    }
    return p;
}

sc_appearance_package *sc_appearance_stage(const char *root, const char *id, sc_skin_rejection *rejection) {
    sc_skin_rejection local;
    sc_skin_rejection *r = rejection ? rejection : &local;
    memset(r, 0, sizeof *r);
    sc_appearance_package *p = stage(root, id, r);
    if (!rejection) {
        sc_skin_rejection_free(r);
    } else if (p) {
        sc_skin_rejection_free(r);
    }
    return p;
}

void sc_appearance_stage_with_fallback(const char *root, const char *id, sc_appearance_staging *out) {
    memset(out, 0, sizeof *out);
    snprintf(out->requested, sizeof out->requested, "%s", id);
    out->package = sc_appearance_stage(root, id, &out->failures[0]);
    if (out->package) {
        return;
    }
    out->failure_count = 1;
    if (strcmp(id, SC_SKIN_DEFAULT_ID) == 0) {
        return;
    }
    out->package = sc_appearance_stage(root, SC_SKIN_DEFAULT_ID, &out->failures[1]);
    if (!out->package) {
        out->failure_count = 2;
    }
}

bool sc_appearance_fell_back(const sc_appearance_staging *s) { return s->package && strcmp(s->package->id, s->requested) != 0; }

void sc_appearance_staging_free(sc_appearance_staging *s) {
    sc_appearance_package_free(s->package);
    for (int i = 0; i < 2; i++) {
        sc_skin_rejection_free(&s->failures[i]);
    }
    memset(s, 0, sizeof *s);
}

// MARK: The session's package

void sc_appearance_init(sc_appearance *a, const char *root, const char *requested, const char *preferences) {
    memset(a, 0, sizeof *a);
    // A folder's name that does not fit stages nothing (the name of a package's folder in it does not fit either), and
    // a file's name that does not fit remembers nothing.
    if (root) {
        snprintf(a->root, sizeof a->root, "%s", root);
    }
    if (preferences && strlen(preferences) < sizeof a->preferences) {
        snprintf(a->preferences, sizeof a->preferences, "%s", preferences);
    }
    sc_appearance_stage_with_fallback(a->root, requested, &a->staging);
    snprintf(a->pending, sizeof a->pending, "%s", a->staging.package ? a->staging.package->id : requested);
}

void sc_appearance_free(sc_appearance *a) {
    sc_appearance_staging_free(&a->staging);
    memset(a, 0, sizeof *a);
}

const sc_appearance_package *sc_appearance_active(const sc_appearance *a) { return a->staging.package; }

bool sc_appearance_choose(sc_appearance *a, const char *id) {
    if (!sc_skin_pin_for(id)) {
        return false;
    }
    snprintf(a->pending, sizeof a->pending, "%s", id);
    if (a->preferences[0]) {
        sc_skin_preference_save(a->preferences, id);
    }
    return true;
}

/// The package showing: its id and digest, or none.
static bool same_package(const sc_appearance_package *x, const sc_appearance_package *y) {
    return (!x && !y) || (x && y && strcmp(x->id, y->id) == 0 && strcmp(x->digest, y->digest) == 0);
}

/// The pending choice staged with its fallback as the active package; whether the package showing changed.
static bool stage_pending(sc_appearance *a) {
    sc_appearance_staging staged;
    sc_appearance_stage_with_fallback(a->root, a->pending, &staged);
    bool changed = !same_package(staged.package, a->staging.package);
    sc_appearance_staging_free(&a->staging);
    a->staging = staged;
    return changed;
}

bool sc_appearance_new_game(sc_appearance *a) {
    const sc_appearance_package *active = a->staging.package;
    if (active && strcmp(a->pending, active->id) == 0) {
        return false;
    }
    return stage_pending(a);
}

bool sc_appearance_play_again(sc_appearance *a, sc_session *s, int64_t seed) {
    sc_session_play_again(s, seed);
    return sc_appearance_new_game(a);
}

bool sc_appearance_retry(sc_appearance *a) { return stage_pending(a); }

bool sc_appearance_unloadable(sc_appearance *a, const char *reason) {
    sc_appearance_staging *s = &a->staging;
    if (!s->package) {
        return false;
    }
    // A staged package leaves room for one more failure: it was the first candidate, or Field after one.
    bool field = strcmp(s->package->id, SC_SKIN_DEFAULT_ID) == 0;
    sc_skin_rejection *r = &s->failures[s->failure_count++];
    sc_skin_rejection_free(r);
    sc_skin_rejection_add(r, s->package->id, s->package->revision, SC_SKIN_UNREADABLE, NULL, reason, NULL, NULL);
    sc_appearance_package_free(s->package);
    s->package = NULL;
    if (field) {
        return false;
    }
    // The first candidate failed: Field, as stageWithFallback falls back.
    s->package = sc_appearance_stage(a->root, SC_SKIN_DEFAULT_ID, &s->failures[s->failure_count]);
    s->failure_count += s->package ? 0 : 1;
    return s->package != NULL;
}

// MARK: SkinPreference

void sc_skin_preference_load(const char *path, char out[65]) {
    char error[256];
    sc_json *file = path && path[0] ? sc_json_read_file(path, error, sizeof error) : NULL;
    const char *id = string_of(file, SC_SKIN_PREFERENCE_KEY);
    snprintf(out, 65, "%s", id && strlen(id) < 65 && sc_skin_pin_for(id) ? id : SC_SKIN_DEFAULT_ID);
    sc_json_free(file);
}

/// Makes the folders a path's file goes in.
static bool make_folders(const char *path) {
    char folder[1024];
    if (snprintf(folder, sizeof folder, "%s", path) >= (int)sizeof folder) {
        return false;
    }
    for (char *c = folder + 1; *c; c++) {
        if (*c != '/') {
            continue;
        }
        *c = 0;
        if (make_folder(folder) != 0 && errno != EEXIST) {
            return false;
        }
        *c = '/';
    }
    return true;
}

bool sc_skin_preference_save(const char *path, const char *id) {
    if (!path || !path[0] || !sc_skin_pin_for(id)) {
        return false;
    }
    char error[256];
    sc_json *file = sc_json_read_file(path, error, sizeof error);
    if (!file || file->type != SC_JSON_OBJECT) {
        sc_json_free(file);
        file = sc_json_object();
    }
    sc_json_set(file, SC_SKIN_PREFERENCE_KEY, sc_json_string(id));
    char *text = sc_json_write_pretty(file);
    sc_json_free(file);
    // Written beside it and moved into place, so that a failed write leaves the last choice whole. A path whose folders
    // can be made (shorter than 1024) leaves room for the name beside it.
    char partial[1100];
    snprintf(partial, sizeof partial, "%s.partial", path);
    bool saved = text && make_folders(path);
    FILE *f = saved ? fopen(partial, "wb") : NULL;
    bool opened = f != NULL;
    saved = opened && fwrite(text, 1, strlen(text), f) == strlen(text);
    saved = opened && fclose(f) == 0 && saved;
#if defined(_WIN32)
    // Windows' rename does not replace a file: the last choice goes only once the new one is written whole.
    if (saved) {
        remove(path);
    }
#endif
    saved = saved && rename(partial, path) == 0;
    if (opened && !saved) {
        remove(partial);
    }
    free(text);
    return saved;
}

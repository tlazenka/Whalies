// Skin switching (milestone 6a): the baked packages staged as SkinLibrary stages its own, with the fallback to Field
// and nothing when neither passes; StadiumSession's choice for the next game, as SkinTests, ReliabilityTests and
// RevisionThreeReleaseTests hold it for a session that stages at the new game (no load runs in the background, so none
// can land late); SkinPreference in its file; and pins on the Swift they port.
//
//   staging        the bundled packages, and copies of them broken one way at a time
//   wardrobe       the choice, the new game, the view's new game, two quick choices, ten resets, retry, recovery
//   preference     the remembered choice: missing, nested, kept keys, refusals
//   changing-room  pins on SkinLibrary, SkinPreference, StadiumSession and the views, and the port's text beside them
//
// A test that breaks a package works on a copy in the scratch folder: a folder of links to the baked files, one of them
// replaced by its own changed bytes, so the originals are never written.

#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#endif

#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32)
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "check.h"
#include "stadium/appearance.h"
#include "stadium/audio.h"
#include "stadium/field_cast.h"
#include "stadium/glb.h"
#include "stadium/json.h"
#include "swift_source.h"

extern const char *stadium_root, *scratch_root;
const sc_cast_package *test_cast_package(int which);

#define LIBRARY_FILE "Sources/StadiumKit/Skin/SkinLibrary.swift"
#define SESSION_FILE "Sources/StadiumKit/Model/StadiumSession.swift"
#define VIEWS_FILE "Sources/StadiumKit/Views/StadiumViews.swift"
#define SPLASH_FILE "Sources/StadiumKit/Views/StadiumSplash.swift"
#define PORT_FILE "Engine/presentation/src/appearance.c"
#define OVERLAYS_FILE "Engine/frontend/src/overlays.c"
#define PLAY_FILE "Engine/tools/play.c"

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static void ticks(sc_session *s, int n) {
    for (int i = 0; i < n; i++) {
        sc_session_advance(s);
    }
}

/// Apps/Stadium/Assets, the baked packages, as an absolute path (links to it are made from elsewhere).
static const char *assets(void) {
    static char root[1024];
    if (!root[0]) {
        char path[1024];
        snprintf(path, sizeof path, "%s/Assets", stadium_root);
#if defined(_WIN32)
        snprintf(root, sizeof root, "%s", path);
#else
        char *real = realpath(path, NULL);
        snprintf(root, sizeof root, "%s", real ? real : path);
        free(real);
#endif
    }
    return root;
}

static bool same(const char *a, const char *b) { return a && b && strcmp(a, b) == 0; }

/// A rejection's description (SkinRejection.description), as the recovery screen shows it; "" for none.
static const char *described(const sc_skin_rejection *r) {
    static char text[2048];
    char *d = sc_skin_rejection_describe(r);
    snprintf(text, sizeof text, "%s", d ? d : "");
    free(d);
    return text;
}

static unsigned char *read_bytes(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *bytes = n >= 0 ? malloc((size_t)n + 1) : NULL;
    if (bytes && fread(bytes, 1, (size_t)n, f) != (size_t)n) {
        free(bytes);
        bytes = NULL;
    }
    fclose(f);
    if (bytes) {
        bytes[n] = 0;
        *size = (size_t)n;
    }
    return bytes;
}

static bool write_bytes(const char *path, const void *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        return false;
    }
    bool ok = fwrite(bytes, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

static bool exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
    }
    return f != NULL;
}

/// Whether every member, companion and athlete the package casts for the session's game is the package's own: their
/// variants' ids start with the package's prefix ("f-" for Field, "s-" for Shapes), as SkinTests' and the release
/// tests' allSatisfy { $0.variant.id.hasPrefix } check. The member count is the bowl's.
static bool cast_is_its_own(const sc_appearance_package *p, const sc_session *s, int *members) {
    char prefix[3] = {p->id[0], '-', 0};
    sc_people people;
    sc_people_make(&people, &p->cast, &s->parameters, s->game.figures, s->game.figure_count);
    *members = people.cast.count;
    bool own = people.cast.count == s->game.figure_count && people.cast.count > 0;
    for (int i = 0; i < people.cast.count; i++) {
        const sc_cast_member *m = &people.cast.members[i];
        own = own && m->index >= 0 && strncmp(p->cast.people[m->role][m->variant].variant, prefix, 2) == 0;
    }
    int companions = 0;
    for (int g = 0; g < people.venue.group_count; g++) {
        for (int c = 0; c < people.venue.groups[g].companion_count; c++, companions++) {
            const sc_companion *n = &people.venue.groups[g].companions[c];
            own = own && n->variant >= 0 && strncmp(p->cast.people[n->role][n->variant].variant, prefix, 2) == 0;
        }
    }
    sc_field_cast field;
    sc_field_cast_make(&field, &p->cast, s->parameters.seed, &s->parameters);
    own = own && companions > 0 && field.count == SC_FIELD_ATHLETES;
    for (int i = 0; i < field.count; i++) {
        own = own && field.athletes[i].variant >= 0 && strncmp(p->cast.people[field.athletes[i].role][field.athletes[i].variant].variant, prefix, 2) == 0;
    }
    sc_people_free(&people);
    return own;
}

/// Two reads of a package's cast alike: its people, their heights and wheelchairs, the seating and construction, the
/// marks' and thought's styles, and the palettes the audio recipes make.
static bool same_cast(const sc_cast_package *a, const sc_cast_package *b) {
    bool alike = a->companions == b->companions && a->constructed_venue == b->constructed_venue && a->constructed_ride == b->constructed_ride &&
                 a->constructed_props == b->constructed_props && a->rounded_seat == b->rounded_seat && a->adult_height == b->adult_height &&
                 a->marks.style == b->marks.style && a->thought_style == b->thought_style;
    for (int r = 0; r < SC_CAST_ROLES; r++) {
        alike = alike && a->count[r] == b->count[r];
        for (int v = 0; alike && v < a->count[r]; v++) {
            alike = strcmp(a->people[r][v].variant, b->people[r][v].variant) == 0;
        }
    }
    sc_audio_palette x = sc_audio_palette_make(a->audio), y = sc_audio_palette_make(b->audio);
    return alike && sc_audio_palette_equal(&x, &y);
}

#if !defined(_WIN32)

// MARK: Copies of the packages

/// Removes a folder of packages that copy_packages made (its packages' folders and their files and links).
static void remove_packages(const char *root) {
    DIR *d = opendir(root);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
            continue;
        }
        char sub[1200];
        snprintf(sub, sizeof sub, "%s/%s", root, e->d_name);
        DIR *files = opendir(sub);
        for (struct dirent *f; files && (f = readdir(files));) {
            if (strcmp(f->d_name, ".") == 0 || strcmp(f->d_name, "..") == 0) {
                continue;
            }
            char file[1500];
            snprintf(file, sizeof file, "%s/%s", sub, f->d_name);
            unlink(file);
        }
        if (files) {
            closedir(files);
            rmdir(sub);
        } else {
            unlink(sub);
        }
    }
    if (d) {
        closedir(d);
    }
    rmdir(root);
}

/// A folder of packages in the scratch folder: for each bundled package a folder of links to its baked files. An
/// empty one when `empty`.
static bool copy_packages(const char *name, bool empty, char root[1024]) {
    char parent[1024];
    snprintf(parent, sizeof parent, "%s/appearance", scratch_root);
    mkdir(scratch_root, 0755);
    mkdir(parent, 0755);
    snprintf(root, 1024, "%.900s/%.100s", parent, name);
    remove_packages(root);
    bool ok = mkdir(root, 0755) == 0;
    for (int i = 0; ok && !empty && i < SC_SKIN_BUNDLED; i++) {
        char from[1100], to[1100];
        snprintf(from, sizeof from, "%s/%s", assets(), sc_skin_pins[i].id);
        snprintf(to, sizeof to, "%s/%s", root, sc_skin_pins[i].id);
        ok = mkdir(to, 0755) == 0;
        DIR *d = opendir(from);
        ok = ok && d;
        int linked = 0;
        for (struct dirent *e; ok && d && (e = readdir(d));) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
                continue;
            }
            char source[1400], link_[1400];
            snprintf(source, sizeof source, "%s/%s", from, e->d_name);
            snprintf(link_, sizeof link_, "%s/%s", to, e->d_name);
            ok = symlink(source, link_) == 0;
            linked++;
        }
        ok = ok && linked > 1;
        if (d) {
            closedir(d);
        }
    }
    return ok;
}

/// A copy's file replaced by its bytes (the original's, through its link, until it is changed) with one change: the
/// byte at `at` (from the end when negative) set to `with`, or (`with` == -1) one byte added at the end, or (`with` ==
/// -2) the file cut to `at` bytes.
static bool change_bytes(const char *root, const char *id, const char *file, long at, int with) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s/%s", root, id, file);
    size_t size = 0;
    unsigned char *bytes = read_bytes(path, &size);
    if (!bytes || unlink(path) != 0) {
        free(bytes);
        return false;
    }
    bool ok;
    if (with == -1) {
        unsigned char *more = realloc(bytes, size + 1);
        ok = more != NULL;
        if (more) {
            bytes = more;
            bytes[size++] = 0;
        }
    } else if (with == -2) {
        ok = at >= 0 && (size_t)at < size;
        size = ok ? (size_t)at : size;
    } else {
        size_t i = at < 0 ? size - (size_t)(-at) : (size_t)at;
        ok = i < size;
        if (ok) {
            bytes[i] = (unsigned char)(bytes[i] == (unsigned char)with ? with ^ 0x55 : with);
        }
    }
    ok = ok && write_bytes(path, bytes, size);
    free(bytes);
    return ok;
}

/// A copy's file replaced by its text (the original's until it is changed) with `from`, which must occur exactly once,
/// made `to`.
static bool change_text(const char *root, const char *id, const char *file, const char *from, const char *to) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s/%s", root, id, file);
    size_t size = 0;
    char *text = (char *)read_bytes(path, &size);
    const char *at = text ? strstr(text, from) : NULL;
    if (!at || strstr(at + 1, from) || unlink(path) != 0) {
        free(text);
        return false;
    }
    size_t head = (size_t)(at - text), from_n = strlen(from), to_n = strlen(to);
    char *changed = malloc(size - from_n + to_n + 1);
    memcpy(changed, text, head);
    memcpy(changed + head, to, to_n);
    memcpy(changed + head + to_n, at + from_n, size - head - from_n);
    bool ok = write_bytes(path, changed, size - from_n + to_n);
    free(changed);
    free(text);
    return ok;
}

/// A copy's file taken away.
static bool take_away(const char *root, const char *id, const char *file) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s/%s", root, id, file);
    return unlink(path) == 0;
}

/// The SHA-256 the bake recorded for a package's asset, from the original manifest.
static bool recorded_sha(const char *id, const char *asset, char out[65]) {
    char path[1200], error[256];
    snprintf(path, sizeof path, "%s/%s/" SC_APPEARANCE_MANIFEST, assets(), id);
    sc_json *m = sc_json_read_file(path, error, sizeof error);
    const sc_json *a = m ? sc_json_get(m, "assets") : NULL;
    const sc_json *entry = a ? sc_json_get(a, asset) : NULL;
    const sc_json *sha = entry ? sc_json_get(entry, "sha256") : NULL;
    bool ok = sha && sha->type == SC_JSON_STRING && strlen(sha->string) == 64;
    snprintf(out, 65, "%s", ok ? sha->string : "");
    sc_json_free(m);
    return ok;
}

/// The SHA-256 of a copy's file as it is now.
static bool file_sha(const char *root, const char *id, const char *file, char out[65]) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s/%s", root, id, file);
    size_t size = 0;
    unsigned char *bytes = read_bytes(path, &size);
    if (bytes) {
        sc_sha256_hex(bytes, size, out);
    }
    free(bytes);
    return bytes != NULL;
}

#endif

// MARK: staging

/// SkinLibrary.stage and stageWithFallback, for the bundled packages as the bake left them.
static void bundled_packages_stage(void) {
    for (int i = 0; i < SC_SKIN_BUNDLED; i++) {
        const sc_skin_pin *pin = &sc_skin_pins[i];
        sc_skin_rejection r;
        sc_appearance_package *p = sc_appearance_stage(assets(), pin->id, &r);
        CHECK(p && same(p->id, pin->id) && p->revision == pin->revision && same(p->digest, pin->digest),
              "the bundled %s stages with its pinned identity (r%d, %.12s)", pin->id, pin->revision, pin->digest);
        CHECK(r.count == 0 && !r.package && !r.issues, "a package that stages leaves no rejection");
        size_t n = p ? strlen(p->dir) : 0, k = strlen(pin->id);
        CHECK(p && n > k && p->dir[n - k - 1] == '/' && strcmp(p->dir + n - k, pin->id) == 0, "its folder is <root>/%s", pin->id);
        // The cast is the one its bake recorded, as the cast tests read it.
        const sc_cast_package *read = test_cast_package(strcmp(pin->id, "field") == 0 ? 0 : 1);
        CHECK(p && read && same_cast(&p->cast, read), "%s's cast, board looks and audio as sc_cast_package_read reads them", pin->id);
        sc_appearance_package_free(p);
        sc_skin_rejection_free(&r);

        sc_appearance_staging s;
        sc_appearance_stage_with_fallback(assets(), pin->id, &s);
        CHECK(s.package && same(s.package->id, pin->id) && same(s.requested, pin->id) && !sc_appearance_fell_back(&s) && s.failure_count == 0,
              "stageWithFallback(%s) stages %s itself", pin->id, pin->id);
        sc_appearance_staging_free(&s);
        CHECK(!s.package && s.failure_count == 0, "a freed staging holds nothing");
    }
    // A rejection is optional.
    sc_appearance_package *p = sc_appearance_stage(assets(), "shapes", NULL);
    CHECK(p && same(p->id, "shapes"), "staging without a rejection to fill");
    sc_appearance_package_free(p);
    CHECK(!sc_appearance_stage(assets(), "nope", NULL), "and a refusal without one");
}

/// An id with no pin is no bundled package, whatever folder it would name.
static void unbundled_ids(void) {
    const char *ids[] = {"nope", "../Assets/field", "Field", ""};
    for (int i = 0; i < 4; i++) {
        sc_skin_rejection r;
        CHECK(!sc_appearance_stage(assets(), ids[i], &r), "%s is not staged", ids[i]);
        char expected[256];
        snprintf(expected, sizeof expected, "%s r0 rejected: %s r0: unreadable(\"no bundled package %s\")", ids[i], ids[i], ids[i]);
        CHECK(strcmp(described(&r), expected) == 0 && r.count == 1 && r.issues[0].reason == SC_SKIN_UNREADABLE && !r.issues[0].resource &&
                  r.issues[0].role == -1,
              "SkinLibrary.stage's words for an id with no pin: %s", described(&r));
        sc_skin_rejection_free(&r);
    }
    sc_appearance_staging s;
    sc_appearance_stage_with_fallback(assets(), "nope", &s);
    CHECK(s.package && same(s.package->id, "field") && sc_appearance_fell_back(&s) && s.failure_count == 1 && same(s.failures[0].package, "nope") &&
              same(s.requested, "nope"),
          "an unknown choice falls back to Field, its failure kept");
    sc_appearance_staging_free(&s);
}

#if !defined(_WIN32)

/// One broken copy of Shapes: staged alone, the rejection's words; then with the fallback, Field.
static void expect_rejected(const char *root, const char *what, const char *expected) {
    sc_skin_rejection r;
    sc_appearance_package *p = sc_appearance_stage(root, "shapes", &r);
    CHECK(!p && strcmp(described(&r), expected) == 0, "%s: %s\n    expected %s", what, described(&r), expected);
    sc_appearance_package_free(p);
    sc_skin_rejection_free(&r);
    sc_appearance_staging s;
    sc_appearance_stage_with_fallback(root, "shapes", &s);
    CHECK(s.package && same(s.package->id, "field") && sc_appearance_fell_back(&s) && s.failure_count == 1 && strcmp(described(&s.failures[0]), expected) == 0,
          "%s: the choice falls back to Field, its rejection kept for the recovery screen", what);
    sc_appearance_staging_free(&s);
}

/// SkinTests' broken packages, as a baked package breaks: each file against its record, the manifest, the cast, the
/// identity, the pin.
static void broken_copies(void) {
    char root[1024], board[65], ball[65], ball_now[65], venue[65], venue_now[65];
    CHECK(recorded_sha("shapes", "board", board) && recorded_sha("shapes", "prop-ball", ball) && recorded_sha("shapes", "venue", venue),
          "the bake's records of three of Shapes' files");

    CHECK(copy_packages("intact", false, root), "a copy of the packages");
    sc_appearance_package *p = sc_appearance_stage(root, "shapes", NULL);
    CHECK(p && same(p->digest, sc_skin_pin_for("shapes")->digest), "an intact copy stages as the bundled one does");
    sc_appearance_package_free(p);

    char expected[1024];
    CHECK(copy_packages("missing", false, root) && take_away(root, "shapes", "board.glb"), "a copy without board.glb");
    expect_rejected(root, "a missing file", "shapes r1 rejected: shapes r1 [board]: unreadable(\"board.glb\")");

    CHECK(copy_packages("changed", false, root) && change_bytes(root, "shapes", "prop-ball.glb", -1, 0x7f) &&
              file_sha(root, "shapes", "prop-ball.glb", ball_now),
          "a copy with one byte of prop-ball.glb changed");
    snprintf(expected, sizeof expected, "shapes r1 rejected: shapes r1 [prop-ball]: badDigest(expected: \"%s\", actual: \"%s\")", ball, ball_now);
    expect_rejected(root, "a changed byte", expected);

    CHECK(copy_packages("longer", false, root) && change_bytes(root, "shapes", "venue.glb", 0, -1) && file_sha(root, "shapes", "venue.glb", venue_now),
          "a copy with a byte added to venue.glb");
    snprintf(expected, sizeof expected, "shapes r1 rejected: shapes r1 [venue]: badDigest(expected: \"%s\", actual: \"%s\")", venue, venue_now);
    expect_rejected(root, "a file of another size", expected);

    // Every issue is reported, in the manifest's order, as the validator reports them.
    CHECK(copy_packages("two", false, root) && change_bytes(root, "shapes", "prop-ball.glb", -1, 0x7f) && take_away(root, "shapes", "board.glb"),
          "a copy with two broken files");
    snprintf(expected, sizeof expected,
             "shapes r1 rejected: shapes r1 [board]: unreadable(\"board.glb\"); shapes r1 [prop-ball]: badDigest(expected: \"%s\", actual: \"%s\")", ball,
             ball_now);
    expect_rejected(root, "two broken files", expected);

    CHECK(copy_packages("unparsed", false, root) && change_bytes(root, "shapes", SC_APPEARANCE_MANIFEST, 100, -2), "a copy with its manifest cut short");
    expect_rejected(root, "a manifest that does not read", "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")");

    CHECK(copy_packages("unidentified", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"package\": {", "\"packaged\": {"),
          "a copy whose manifest names no package");
    expect_rejected(root, "a manifest with no package", "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")");

    CHECK(copy_packages("unrevised", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"revision\": 1\n", "\"revision\": \"1\"\n"),
          "a copy whose revision is not a number");
    expect_rejected(root, "a revision that is not a number", "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")");

    CHECK(copy_packages("escape", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"file\": \"board.glb\"", "\"file\": \"../field/board.glb\""),
          "a copy whose record of the board names a file outside its folder");
    expect_rejected(root, "a record outside the folder", "shapes r1 rejected: shapes r1 [board]: unreadable(\"assets.json\")");

    CHECK(copy_packages("unrecorded", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"bytes\": 4468,", "\"bytes\": 4468.5,"),
          "a copy whose record of the board has a size that is not a count");
    expect_rejected(root, "a record that is not a record", "shapes r1 rejected: shapes r1 [board]: unreadable(\"assets.json\")");

    CHECK(copy_packages("uncast", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"cast\": {", "\"casting\": {"),
          "a copy whose manifest records no cast");
    expect_rejected(root, "no cast", "shapes r1 rejected: shapes r1: unreadable(\"assets.json: no cast this presentation reads\")");

    // Identity: the package's own id, the folder's name and the pin.
    CHECK(copy_packages("renamed", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"id\": \"shapes\",\n    \"revision\": 1",
                                                               "\"id\": \"field\",\n    \"revision\": 1"),
          "a copy of Shapes that calls itself Field");
    expect_rejected(root, "another package's id", "field r1 rejected: field r1: badIdentity(\"package field staged as shapes\")");

    const char *zeros = "0000000000000000000000000000000000000000000000000000000000000000";
    char from[128], to[128];
    snprintf(from, sizeof from, "\"digest\": \"%s\"", sc_skin_pin_for("shapes")->digest);
    snprintf(to, sizeof to, "\"digest\": \"%s\"", zeros);
    CHECK(copy_packages("repinned", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, from, to), "a copy with another digest at r1");
    snprintf(expected, sizeof expected, "shapes r1 rejected: shapes r1: badDigest(expected: \"%s\", actual: \"%s\")", sc_skin_pin_for("shapes")->digest, zeros);
    expect_rejected(root, "the pinned revision with other contents", expected);

    // The pin binds its own revision only: another revision of the package, whatever its digest, is not the pinned
    // one, and stages.
    CHECK(copy_packages("revised", false, root) && change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"revision\": 1\n", "\"revision\": 2\n") &&
              change_text(root, "shapes", SC_APPEARANCE_MANIFEST, from, to),
          "a copy at revision 2, with another digest");
    p = sc_appearance_stage(root, "shapes", NULL);
    CHECK(p && p->revision == 2 && same(p->digest, zeros), "a revision the pins do not name stages");
    sc_appearance_package_free(p);

    // An id too long to be one.
    char long_id[160];
    snprintf(long_id, sizeof long_id, "\"id\": \"%s%s\",\n    \"revision\": 1", zeros, "shapes");
    CHECK(copy_packages("long-id", false, root) &&
              change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"id\": \"shapes\",\n    \"revision\": 1", long_id),
          "a copy whose id is 70 characters long");
    expect_rejected(root, "an id too long", "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")");

    // A pinned package's folder missing: its manifest does not read.
    CHECK(copy_packages("folderless", false, root), "a copy");
    char folder[1100];
    snprintf(folder, sizeof folder, "%s/shapes", root);
    DIR *d = opendir(folder);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
            take_away(root, "shapes", e->d_name);
        }
    }
    if (d) {
        closedir(d);
    }
    CHECK(rmdir(folder) == 0, "without the Shapes folder");
    expect_rejected(root, "no folder", "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")");
}

/// SkinTests.aFailedChoiceFallsBackToFieldAndAFailedFieldStopsAtRecovery: never a partial mix.
static void neither_passes(void) {
    char root[1024];
    CHECK(copy_packages("neither", false, root) && take_away(root, "shapes", "board.glb") &&
              change_bytes(root, "field", SC_APPEARANCE_MANIFEST, 64, -2),
          "a copy with both packages broken");
    sc_appearance_staging s;
    sc_appearance_stage_with_fallback(root, "shapes", &s);
    CHECK(!s.package && !sc_appearance_fell_back(&s) && s.failure_count == 2 && same(s.failures[0].package, "shapes") && same(s.failures[1].package, "field"),
          "no package, and both failures in order: %d", s.failure_count);
    CHECK(strcmp(described(&s.failures[1]), "field r0 rejected: field r0: unreadable(\"assets.json\")") == 0, "Field's: %s", described(&s.failures[1]));
    sc_appearance_staging_free(&s);
    // Field asked for and broken: no second try.
    sc_appearance_stage_with_fallback(root, "field", &s);
    CHECK(!s.package && s.failure_count == 1 && same(s.failures[0].package, "field") && same(s.requested, "field"), "a failed Field is tried once");
    sc_appearance_staging_free(&s);
    // Stage the Field additions with the rest of its art. Shapes remains independent.
    static const char *const daylight[] = {"board-trim.glb", "clouds.glb", "grounds.glb", "terrace.glb", "outfield.glb"};
    CHECK(copy_packages("daylight", false, root), "a copy for testing Field's daylight art");
    for (size_t i = 0; i < SC_COUNT(daylight); i++) {
        CHECK(take_away(root, "field", daylight[i]), "the copy includes %s", daylight[i]);
    }
    sc_appearance_stage_with_fallback(root, "field", &s);
    CHECK(!s.package && s.failure_count == 1, "Field rejects incomplete daylight art");
    const char *report = s.failure_count == 1 ? described(&s.failures[0]) : "";
    for (size_t i = 0; i < SC_COUNT(daylight); i++) {
        CHECK(strstr(report, daylight[i]), "Field reports the missing %s", daylight[i]);
    }
    sc_appearance_staging_free(&s);
    sc_appearance_stage_with_fallback(root, "shapes", &s);
    CHECK(s.package && same(s.package->id, "shapes") && !s.failure_count, "Shapes loads without Field's daylight art");
    sc_appearance_staging_free(&s);
    // An empty folder of packages.
    CHECK(copy_packages("empty", true, root), "an empty folder of packages");
    sc_appearance_stage_with_fallback(root, "shapes", &s);
    CHECK(!s.package && s.failure_count == 2 && strcmp(described(&s.failures[0]), "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")") == 0,
          "nothing to stage: %s", described(&s.failures[0]));
    sc_appearance_staging_free(&s);
}

#endif

void test_appearance_staging(void) {
    bundled_packages_stage();
    unbundled_ids();
#if !defined(_WIN32)
    broken_copies();
    neither_passes();
#endif
}

// MARK: wardrobe

/// SkinTests.aSessionNeverStartsWithoutABoundPackage: the package asked for, a choice that waits through a reset that
/// does not apply it, and the next game's.
static void a_session_never_starts_without_a_bound_package(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "shapes", "");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    const sc_appearance_package *shapes = sc_appearance_active(&a);
    int members = 0;
    CHECK(shapes && same(shapes->id, "shapes") && same(a.pending, "shapes") && cast_is_its_own(shapes, &s, &members) && members == 192,
          "the session starts on Shapes, every member of its 192 cast from it (%d)", members);
    CHECK(sc_appearance_choose(&a, "field") && same(a.pending, "field"), "a choice of Field");
    sc_session_reset(&s, &p);
    CHECK(sc_appearance_active(&a) == shapes && same(a.pending, "field"), "a reset that does not apply the choice keeps Shapes");
    CHECK(sc_appearance_play_again(&a, &s, 7), "play again changes the package");
    const sc_appearance_package *field = sc_appearance_active(&a);
    CHECK(field && same(field->id, "field") && cast_is_its_own(field, &s, &members) && s.parameters.seed == 7, "the next game is Field's, its people Field's");
    sc_session_free(&s);
    sc_appearance_free(&a);
}

/// ReliabilityTests.aStagedChoiceIsUsedByTheNextGameOnly.
static void a_staged_choice_is_used_by_the_next_game_only(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "field", "");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    const sc_appearance_package *field = sc_appearance_active(&a);
    CHECK(sc_appearance_choose(&a, "shapes"), "a choice of Shapes");
    ticks(&s, 30);
    CHECK(sc_appearance_active(&a) == field && same(field->id, "field"), "a menu choice made during play is pending");
    int play = s.play_id;
    CHECK(sc_appearance_play_again(&a, &s, 11), "the next game");
    const sc_appearance_package *shapes = sc_appearance_active(&a);
    CHECK(shapes && same(shapes->id, "shapes") && same(shapes->digest, sc_skin_pin_for("shapes")->digest) && !sc_appearance_fell_back(&a.staging) &&
              a.staging.failure_count == 0 && s.play_id == play + 1,
          "the next game takes the choice, staged whole");
    sc_session_free(&s);
    sc_appearance_free(&a);
}

/// RevisionThreeReleaseTests.aStagedPackageWaitsThroughSuspendResizeAndRestartForTheNextGame.
static void a_staged_package_waits_through_suspend_resize_and_restart(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "field", "");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    // Before play: the first layout is adopted as a fresh game, but that is not the next game a choice waits for (a
    // front end tells the appearance of a new game only at play again).
    CHECK(sc_appearance_choose(&a, "shapes"), "a choice of Shapes");
    int fresh = s.play_id;
    CHECK(sc_session_view_resized(&s, 820, 1180, 21) && s.play_id == fresh + 1 && s.parameters.picture.width == sc_fixed_from_double(820),
          "the first layout adopted as a fresh game");
    CHECK(same(sc_appearance_active(&a)->id, "field") && same(a.pending, "shapes"), "the package stays, the choice waits");
    // During play: a held input, a suspension, a later resize and a resumed run all keep the current package.
    ticks(&s, 150);
    int play = s.play_id;
    sc_picture_parameters picture = s.parameters.picture;
    CHECK(sc_session_finger_began(&s, 410, 700), "a finger down");
    ticks(&s, 3);
    sc_session_finger_cancelled(&s);
    sc_session_finger_cancelled(&s);
    CHECK(!sc_session_view_resized(&s, 1180, 820, 22) && s.parameters.picture.width == picture.width && s.parameters.picture.height == picture.height &&
              s.play_id == play,
          "a later resize keeps the recorded picture and the game");
    ticks(&s, 30);
    int cancelled = 0;
    for (int i = 0; i < s.input_count; i++) {
        cancelled += s.inputs[i].finger.phase == SC_TOUCH_CANCELLED;
    }
    int members = 0;
    CHECK(cancelled == 1, "the held input is cancelled once: %d", cancelled);
    CHECK(same(sc_appearance_active(&a)->id, "field") && s.play_id == play && cast_is_its_own(sc_appearance_active(&a), &s, &members),
          "still Field's game and people");
    // The restart: the next game takes the staged package, with its own cast, seating and field.
    CHECK(sc_appearance_play_again(&a, &s, 23), "the restart changes the package");
    const sc_appearance_package *shapes = sc_appearance_active(&a);
    CHECK(shapes && same(shapes->id, "shapes") && s.play_id == play + 1 && cast_is_its_own(shapes, &s, &members) && members == 192,
          "Shapes' game, its people Shapes'");
    // A choice and a new game at once: the new game stages the choice itself, and no load is left to land later.
    CHECK(sc_appearance_choose(&a, "field") && sc_appearance_play_again(&a, &s, 24) && same(sc_appearance_active(&a)->id, "field") &&
              s.play_id == play + 2,
          "the choice made just before a new game is that game's");
    sc_session_free(&s);
    sc_appearance_free(&a);
}

/// ReliabilityTests.aLateLoadNeverReplacesTheCurrentPackageOrScene, as it holds with no background load: two quick
/// choices leave the newer pending, and nothing replaces the active package mid-game.
static void two_quick_choices(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "field", "");
    const sc_appearance_package *field = sc_appearance_active(&a);
    CHECK(sc_appearance_choose(&a, "shapes") && sc_appearance_choose(&a, "field") && same(a.pending, "field"), "the newer choice is the one pending");
    CHECK(sc_appearance_active(&a) == field, "and nothing replaced the active package");
    CHECK(!sc_appearance_new_game(&a) && sc_appearance_active(&a) == field, "a new game on the package showing changes nothing, nor stages again");
    sc_appearance_free(&a);
}

/// RevisionThreeReleaseTests.tenResetsLeaveNothingOfTheGamesBefore, the package's part: each new game takes the
/// choice made for it, whole, and a new game without one keeps the package staged.
static void ten_resets(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "field", "");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    int play = s.play_id;
    for (int k = 1; k <= 10; k++) {
        const char *next = k % 2 ? "shapes" : "field";
        CHECK(sc_appearance_choose(&a, next), "a choice of %s", next);
        bool changed = sc_appearance_play_again(&a, &s, 100 + k);
        const sc_appearance_package *active = sc_appearance_active(&a);
        int members = 0;
        CHECK(changed && active && same(active->id, next) && a.staging.failure_count == 0 && s.play_id == play + 1 && cast_is_its_own(active, &s, &members),
              "reset %d: %s, staged whole, its people its own", k, next);
        ticks(&s, 240);
        CHECK(!sc_appearance_play_again(&a, &s, 200 + k) && sc_appearance_active(&a) == active && s.play_id == play + 2,
              "reset %d: a new game with no new choice keeps the package staged", k);
        play = s.play_id;
    }
    sc_session_free(&s);
    sc_appearance_free(&a);
}

/// A choice with no pin changes nothing.
static void unpinned_choices(void) {
    sc_appearance a;
    char preferences[1024];
    snprintf(preferences, sizeof preferences, "%s/appearance/unpinned/preferences.json", scratch_root);
    remove(preferences);
    sc_appearance_init(&a, assets(), "field", preferences);
    CHECK(!sc_appearance_choose(&a, "nope") && !sc_appearance_choose(&a, "") && same(a.pending, "field") && !exists(preferences),
          "an id with no pin is refused, pending nothing and remembering nothing");
    CHECK(sc_appearance_choose(&a, "shapes") && exists(preferences), "a choice is remembered for the next launch");
    char remembered[65];
    sc_skin_preference_load(preferences, remembered);
    CHECK(same(remembered, "shapes"), "as SkinPreference loads it: %s", remembered);
    sc_appearance_free(&a);
    remove(preferences);
}

#if !defined(_WIN32)

/// The recovery: nothing staged, retries, and the packages back.
static void recovery(void) {
    char root[1024];
    CHECK(copy_packages("recovery", true, root), "an empty folder of packages");
    sc_appearance a;
    sc_appearance_init(&a, root, "shapes", "");
    CHECK(!sc_appearance_active(&a) && a.staging.failure_count == 2 && same(a.pending, "shapes"),
          "nothing staged: no package, both failures, and the choice still the one asked for");
    CHECK(!sc_appearance_retry(&a) && !sc_appearance_active(&a) && a.staging.failure_count == 2, "Try Again with nothing changed: still nothing");
    CHECK(copy_packages("recovery", false, root), "the packages back in their folder");
    CHECK(sc_appearance_retry(&a) && sc_appearance_active(&a) && same(sc_appearance_active(&a)->id, "shapes") && a.staging.failure_count == 0,
          "Try Again stages the choice");
    sc_appearance_free(&a);
    // A new game with nothing staged stages the choice too (reset's pendingSkin != skin?.id with no skin).
    CHECK(copy_packages("recovery", true, root), "the packages gone again");
    sc_appearance_init(&a, root, "field", "");
    CHECK(!sc_appearance_active(&a) && a.staging.failure_count == 1 && copy_packages("recovery", false, root), "Field alone failed, then back");
    CHECK(sc_appearance_new_game(&a) && same(sc_appearance_active(&a)->id, "field"), "the next new game stages it");
    sc_appearance_free(&a);
    // Try Again stages the choice again even when it is the package showing: a package whose files changed meanwhile
    // is another package, which the front end loads.
    CHECK(copy_packages("swap", false, root), "the packages");
    sc_appearance_init(&a, root, "shapes", "");
    const char *zeros = "0000000000000000000000000000000000000000000000000000000000000000";
    char from[128], to[128];
    snprintf(from, sizeof from, "\"digest\": \"%s\"", sc_skin_pin_for("shapes")->digest);
    snprintf(to, sizeof to, "\"digest\": \"%s\"", zeros);
    CHECK(same(sc_appearance_active(&a)->digest, sc_skin_pin_for("shapes")->digest) &&
              change_text(root, "shapes", SC_APPEARANCE_MANIFEST, "\"revision\": 1\n", "\"revision\": 2\n") &&
              change_text(root, "shapes", SC_APPEARANCE_MANIFEST, from, to),
          "Shapes showing, then its files replaced by revision 2");
    CHECK(sc_appearance_retry(&a) && sc_appearance_active(&a)->revision == 2 && same(sc_appearance_active(&a)->digest, zeros),
          "Try Again: the package showing changed");
    CHECK(!sc_appearance_retry(&a), "and again, nothing changed");
    sc_appearance_free(&a);
}

#endif

/// A package that staged but whose art a front end could not load is a failed candidate: Field takes its place, and
/// with Field unloadable too none shows, the reasons the recovery screen's; Try Again stages the choice again.
static void unloadable(void) {
    sc_appearance a;
    sc_appearance_init(&a, assets(), "shapes", "");
    CHECK(sc_appearance_unloadable(&a, "venue.glb did not load"), "an unloadable choice: Field to load in its place");
    CHECK(same(sc_appearance_active(&a)->id, "field") && sc_appearance_fell_back(&a.staging) && a.staging.failure_count == 1 &&
              strcmp(described(&a.staging.failures[0]), "shapes r1 rejected: shapes r1: unreadable(\"venue.glb did not load\")") == 0 &&
              same(a.pending, "shapes"),
          "Field staged, the choice's failure kept, the choice still pending: %s", described(&a.staging.failures[0]));
    CHECK(!sc_appearance_unloadable(&a, "board.glb did not load") && !sc_appearance_active(&a) && a.staging.failure_count == 2 &&
              strcmp(described(&a.staging.failures[1]), "field r3 rejected: field r3: unreadable(\"board.glb did not load\")") == 0,
          "Field unloadable too: none shows, both reasons in order");
    CHECK(!sc_appearance_unloadable(&a, "again") && a.staging.failure_count == 2, "with no package showing, nothing more to unload");
    CHECK(sc_appearance_retry(&a) && same(sc_appearance_active(&a)->id, "shapes") && a.staging.failure_count == 0, "Try Again stages the choice again");
    sc_appearance_free(&a);
    // Field unloadable when asked for: no second candidate.
    sc_appearance_init(&a, assets(), "field", "");
    CHECK(!sc_appearance_unloadable(&a, "venue.glb did not load") && !sc_appearance_active(&a) && a.staging.failure_count == 1, "Field alone: none shows");
    sc_appearance_free(&a);
    // After a fallback, Field's failure follows the choice's.
    sc_appearance_init(&a, assets(), "nope", "");
    CHECK(sc_appearance_fell_back(&a.staging) && same(a.pending, "field"), "an unknown request falls back, and Field is the choice from then on");
    CHECK(!sc_appearance_unloadable(&a, "board.glb did not load") && !sc_appearance_active(&a) && a.staging.failure_count == 2 &&
              same(a.staging.failures[0].package, "nope") && same(a.staging.failures[1].package, "field"),
          "both reasons, in order");
    sc_appearance_free(&a);
#if !defined(_WIN32)
    // The choice unloadable and Field failing its checks: nothing.
    char root[1024];
    CHECK(copy_packages("unloadable", false, root) && change_bytes(root, "field", SC_APPEARANCE_MANIFEST, 64, -2), "a copy with Field broken");
    sc_appearance_init(&a, root, "shapes", "");
    CHECK(!sc_appearance_unloadable(&a, "venue.glb did not load") && !sc_appearance_active(&a) && a.staging.failure_count == 2 &&
              strcmp(described(&a.staging.failures[1]), "field r0 rejected: field r0: unreadable(\"assets.json\")") == 0,
          "the fallback fails its checks: %s", described(&a.staging.failures[1]));
    sc_appearance_free(&a);
#endif
}

void test_appearance_session(void) {
    a_session_never_starts_without_a_bound_package();
    a_staged_choice_is_used_by_the_next_game_only();
    a_staged_package_waits_through_suspend_resize_and_restart();
    two_quick_choices();
    ten_resets();
    unpinned_choices();
#if !defined(_WIN32)
    recovery();
#endif
    unloadable();
}

// MARK: preference

void test_appearance_preference(void) {
    char folder[1024], path[1200], other[1200];
    snprintf(folder, sizeof folder, "%s/appearance/preferences", scratch_root);
    char out[65];
    // No file, an empty path and no path remember nothing.
    snprintf(path, sizeof path, "%s/missing.json", folder);
    sc_skin_preference_load(path, out);
    CHECK(same(out, SC_SKIN_DEFAULT_ID), "no file: the default, %s", out);
    sc_skin_preference_load("", out);
    CHECK(same(out, "field"), "no path: Field");
    sc_skin_preference_load(NULL, out);
    CHECK(same(out, "field"), "a NULL path: Field");
    CHECK(!sc_skin_preference_save("", "shapes") && !sc_skin_preference_save(NULL, "shapes"), "nowhere to save");

    // Saved into folders that do not exist yet, and loaded back.
    snprintf(path, sizeof path, "%s/nested/stadium/preferences.json", folder);
    char partial[1300], nested[1200];
    snprintf(partial, sizeof partial, "%s.partial", path);
    // From no folders at all, each run.
    remove(path);
#if !defined(_WIN32)
    snprintf(nested, sizeof nested, "%s/nested/stadium", folder);
    rmdir(nested);
    snprintf(nested, sizeof nested, "%s/nested", folder);
    rmdir(nested);
#endif
    CHECK(!exists(path), "no preferences yet");
    CHECK(sc_skin_preference_save(path, "shapes") && exists(path) && !exists(partial), "a save makes its folders, and leaves no partial file");
    sc_skin_preference_load(path, out);
    CHECK(same(out, "shapes"), "the choice remembered: %s", out);
    size_t size = 0;
    unsigned char *before = read_bytes(path, &size);
    CHECK(!sc_skin_preference_save(path, "nope"), "an id with no pin is not saved");
    size_t after_size = 0;
    unsigned char *after = read_bytes(path, &after_size);
    CHECK(before && after && size == after_size && memcmp(before, after, size) == 0, "and the file is as it was");
    free(before);
    free(after);
    CHECK(sc_skin_preference_save(path, "field"), "saved again");
    sc_skin_preference_load(path, out);
    CHECK(same(out, "field"), "a later choice replaces the earlier");

    // Other keys are kept, as other settings in the defaults are.
    snprintf(other, sizeof other, "%s/other.json", folder);
    const char *text = "{\"volume\": [1, 2], \"" SC_SKIN_PREFERENCE_KEY "\": \"field\"}";
    CHECK(write_bytes(other, text, strlen(text)) && sc_skin_preference_save(other, "shapes"), "a file with another key");
    char error[256];
    sc_json *j = sc_json_read_file(other, error, sizeof error);
    const sc_json *volume = j ? sc_json_get(j, "volume") : NULL, *skin = j ? sc_json_get(j, SC_SKIN_PREFERENCE_KEY) : NULL;
    CHECK(volume && volume->type == SC_JSON_ARRAY && volume->count == 2 && skin && skin->type == SC_JSON_STRING && same(skin->string, "shapes") &&
              j->count == 2,
          "the other key kept beside the choice");
    sc_json_free(j);

    // What does not read as a remembered pinned id remembers nothing.
    const char *unreadable[] = {"{\"" SC_SKIN_PREFERENCE_KEY "\": \"nope\"}", "{\"" SC_SKIN_PREFERENCE_KEY "\": 1}", "[\"shapes\"]", "{\"shapes\"", ""};
    for (int i = 0; i < (int)(sizeof unreadable / sizeof unreadable[0]); i++) {
        CHECK(write_bytes(other, unreadable[i], strlen(unreadable[i])), "a file");
        sc_skin_preference_load(other, out);
        CHECK(same(out, "field"), "%s remembers nothing: %s", unreadable[i], out);
    }
    // A file that does not read is replaced by the choice alone.
    CHECK(write_bytes(other, "{\"shapes\"", 9) && sc_skin_preference_save(other, "shapes"), "saved over a file that does not read");
    j = sc_json_read_file(other, error, sizeof error);
    skin = j ? sc_json_get(j, SC_SKIN_PREFERENCE_KEY) : NULL;
    CHECK(j && j->type == SC_JSON_OBJECT && j->count == 1 && skin && same(skin->string, "shapes"), "the choice alone");
    sc_json_free(j);

    // A folder that cannot be made: a file stands in its way.
    char blocked[1200];
    snprintf(blocked, sizeof blocked, "%s/blocked", folder);
    CHECK(write_bytes(blocked, "x", 1), "a file where a folder would go");
    snprintf(path, sizeof path, "%s/blocked/stadium/preferences.json", folder);
    snprintf(partial, sizeof partial, "%s.partial", path);
    CHECK(!sc_skin_preference_save(path, "shapes") && !exists(path) && !exists(partial), "a save that cannot be made fails, and leaves nothing");
    remove(blocked);
#if !defined(_WIN32)
    // A folder in the file's place: nothing is written over it, and nothing is left beside it.
    snprintf(path, sizeof path, "%s/a-folder", folder);
    snprintf(partial, sizeof partial, "%s.partial", path);
    char inside[1300];
    snprintf(inside, sizeof inside, "%s/kept.json", path);
    mkdir(path, 0755);
    CHECK(write_bytes(inside, "{}", 2) && !sc_skin_preference_save(path, "shapes") && !exists(partial) && exists(inside),
          "a save over a folder fails, and leaves the folder and nothing else");
    remove(inside);
    rmdir(path);
#endif
    remove(other);
    // A name too long for its partial file beside it is refused, not cut short.
    char long_path[1200];
    memset(long_path, 'a', sizeof long_path - 1);
    long_path[sizeof long_path - 1] = 0;
    memcpy(long_path, folder, strlen(folder));
    long_path[strlen(folder)] = '/';
    CHECK(!sc_skin_preference_save(long_path, "shapes"), "a file name too long to write beside is refused");
    sc_appearance a;
    sc_appearance_init(&a, assets(), "shapes", long_path);
    CHECK(!a.preferences[0] && sc_appearance_choose(&a, "field"), "an appearance with such a file remembers nothing, and still chooses");
    sc_appearance_free(&a);
    sc_appearance_init(&a, long_path, "shapes", "");
    CHECK(!sc_appearance_active(&a) && a.staging.failure_count == 2 &&
              strcmp(described(&a.staging.failures[0]), "shapes r0 rejected: shapes r0: unreadable(\"assets.json\")") == 0,
          "and a folder name too long is no folder: %s", described(&a.staging.failures[0]));
    sc_appearance_free(&a);
    CHECK(!sc_appearance_stage("", "field", NULL) && !sc_appearance_stage(NULL, "field", NULL), "nor is no name");
}

// MARK: changing-room

void test_appearance_pins(void) {
    swift_pin pins[] = {
        // Staging (SkinLibrary.stage and stageWithFallback, pinned with the enum in 4a's skin-library), and what the port
        // leaves out: the cache (staging a baked package checks its files each time) and the background stager.
        {LIBRARY_FILE, "final class SkinCache:", "db1673d66752d340b61750df2750b8f1f4d0b9b39acaf5ee5c0945ab01df969f"},
        {LIBRARY_FILE, "final class SkinStager {", "72c0a031021e0e12f99e7cf338c5769babf8a11636a783ff43884119425a937a"},
        {LIBRARY_FILE, "enum SkinPreference {", "e78fef6ed2e3187726994d6bdc5f300e473e631d8723482f0c903e1784b6e251"},
        // The session's package: the staging at launch, the cast and seating for it, the choice, the retry, the guard on
        // starting (reset, playAgain and viewResized are pinned with the session in 3a).
        {SESSION_FILE, "    init(skin requested", "ae9bf4a34a72a211447f251bd25810ceb2258ca951107165c0e89176939b30fd"},
        {SESSION_FILE, "    private func populate() {", "e56416bddf40d06d859372ba0ce5808737b24f5f46eba98a18553449e1cbdb07"},
        {SESSION_FILE, "    func chooseSkin(_ id", "5dd3351e959c9344dede0106652f73a04f4e55d8feb4c6e1cad5cd4223b658ef"},
        {SESSION_FILE, "    func retrySkin() {", "7b9863de25822d9164999dcc04b8b352d9852c6a462ea93a5403dd01cc6804e1"},
        {SESSION_FILE, "    func start() {", "44f7555cece0525dae8252d11246bd4d81191f35be8513caa1cdc3ce6a9226da"},
        // The views: the root's choice of the ride or the recovery screen, and the recovery screen.
        {VIEWS_FILE, "public struct StadiumRootView: View {", "d838d13925b5c08333a71f4944fd70c552462103595193040dc434d0b0d8be9d"},
        {VIEWS_FILE, "struct SkinRecoveryView: View {", "1830e019cd83af48a5040ca2cecad3d0acc142b1030c1a7d31f2d0fafba29e95"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));

    // SkinPreference's key and its rules.
    CHECK(swift_occurrences(LIBRARY_FILE, "    static let key = \"" SC_SKIN_PREFERENCE_KEY "\"") == 1, "SkinPreference.key is the port's");
    CHECK(swift_occurrences(LIBRARY_FILE, "        return SkinLibrary.pinned[id] == nil ? SkinLibrary.defaultID : id") == 1 &&
              swift_occurrences(LIBRARY_FILE, "        guard SkinLibrary.pinned[id] != nil else { return }") == 1,
          "SkinPreference loads a pinned id or the default, and saves only a pinned one");
    // SkinLibrary.stage's words, written again in the port.
    CHECK(swift_occurrences(LIBRARY_FILE, "reason: .unreadable(\"no bundled package \\(id)\"))]))") == 1 &&
              swift_occurrences(PORT_FILE, "\"no bundled package %s\"") == 1,
          "the words for an id with no pin");
    CHECK(swift_occurrences(LIBRARY_FILE, "reason: .badIdentity(\"package \\(skin.id) staged as \\(id)\"))") == 1 &&
              swift_occurrences(PORT_FILE, "\"package %s staged as %s\"") == 1,
          "the words for a package staged under another id");
    CHECK(swift_occurrences(LIBRARY_FILE, "            if let pin = pinned[skin.id], pin.revision == skin.revision, pin.digest != skin.digest {") == 1 &&
              swift_occurrences(PORT_FILE, "    if (pin && pin->revision == p->revision && strcmp(pin->digest, p->digest) != 0) {") == 1,
          "the pin binds its own revision only");
    // The session's rules.
    CHECK(swift_occurrences(SESSION_FILE, "        pendingSkin = staged.skin?.id ?? requested") == 1 &&
              swift_occurrences(PORT_FILE, "a->staging.package ? a->staging.package->id : requested") == 1,
          "the pending choice at launch is the package staged, else the request");
    CHECK(swift_occurrences(SESSION_FILE, "            if pendingSkin != skin?.id {") == 1 && swift_occurrences(PORT_FILE, "if (active && strcmp(a->pending, active->id) == 0) {") == 1,
          "a new game stages its choice when it is not the package showing");
    CHECK(swift_occurrences(SESSION_FILE, "        guard timer == nil, skin != nil else { return }") == 1, "the session never starts without a package");
    CHECK(swift_occurrences(SESSION_FILE, "    func playAgain() { reset(to: Self.play(Self.base(viewSize)), applyPendingSkin: true) }") == 1 &&
              swift_occurrences(SESSION_FILE, "applyPendingSkin: true") == 1,
          "only play again applies the choice");

    // The menu's Appearance section, and the port's line for it.
    CHECK(swift_occurrences(VIEWS_FILE, "            Section(\"Appearance\") {") == 1 &&
              swift_occurrences(VIEWS_FILE, "                Picker(selection: Binding(get: { session.pendingSkin }, set: { session.chooseSkin($0) })) {") == 1 &&
              swift_occurrences(VIEWS_FILE, "                    Label(\"Appearance for the next game\", systemImage: \"paintpalette\")") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "\"Appearance for the next game: %s (A)\"") == 1,
          "the menu's Appearance for the next game");
    CHECK(swift_occurrences(VIEWS_FILE, "                Text(\"Now showing \\(SkinLibrary.displayName(session.skin?.id ?? SkinLibrary.defaultID))\")") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "\"Now showing %s\"") == 1,
          "Now showing");
    // Keep the Swift reference pinned separately from the shorter raylib copy.
    CHECK(swift_occurrences(VIEWS_FILE, "            Text(\"Stadium can\\u{2019}t start\")") == 1 &&
              swift_occurrences(VIEWS_FILE, "            Text(\"The appearance packages did not pass their checks, so the ride has not started.\")") == 1 &&
              swift_occurrences(VIEWS_FILE, "            Button(\"Try Again\") { session.retrySkin() }") == 1,
          "the Swift recovery screen");
    CHECK(swift_occurrences(PLAY_FILE, "InitWindow(width, height, \"Ms Gray Whale-Clooney\");") == 1, "the raylib window title");
    CHECK(swift_occurrences(OVERLAYS_FILE, "#define RECOVERY_TITLE \"Error starting Stadium\"") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "#define RECOVERY_BODY \"Error loading appearance packages\"") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "#define RECOVERY_DIAGNOSTICS \"diagnostics\"") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "sc_skin_rejection_describe(") == 0 && swift_occurrences(PLAY_FILE, "sc_skin_rejection_describe(") == 1,
          "raylib keeps package details in the console");
    CHECK(swift_occurrences(OVERLAYS_FILE, "#define RECOVERY_BUTTON \"Retry\"") == 1 && swift_occurrences(PLAY_FILE, "sc_appearance_retry(&g->appearance);") == 1,
          "Retry checks the packages again");
    CHECK(swift_occurrences(VIEWS_FILE, "        VStack(spacing: 16) {") == 1 && swift_occurrences(VIEWS_FILE, "                VStack(alignment: .leading, spacing: 8) {") == 1 &&
              swift_occurrences(VIEWS_FILE, "            .frame(maxHeight: 220)") == 1 && swift_occurrences(VIEWS_FILE, "        .padding(24)") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "pad = 24 * k, gap = 16 * k") == 1 && swift_occurrences(OVERLAYS_FILE, "pad = 24 * k, inner = w - 2 * pad;") == 1,
          "the summary retains the Swift spacing and padding");
    CHECK(swift_occurrences(SPLASH_FILE, "    static let blue = Color(.sRGB, red: 0, green: 114.0 / 255.0, blue: 206.0 / 255.0, opacity: 1)") == 1 &&
              swift_occurrences(OVERLAYS_FILE, "(Color){0, 114, 206, 255}") == 2 && swift_occurrences(VIEWS_FILE, "            StadiumSplash.blue.ignoresSafeArea()") == 1,
          "the splash's blue behind it, and in its button's title");
}

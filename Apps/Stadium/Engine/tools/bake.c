// stadium-bake: bakes a skin package's art to .glb, or checks committed assets against a fresh bake. Field's package is
// built with FieldConstruction (sc_bake_field), any other with StadiumKit's Revision 1 construction (sc_bake_shapes).
//
//   stadium-bake PACKAGE_DIR OUT_DIR               write the .glb files and assets.json into OUT_DIR
//   stadium-bake --check PACKAGE_DIR ASSET_DIR     compare a fresh bake with the files in ASSET_DIR
//   stadium-bake [--check] --mascots DIR           the same for the cart's occupants, which no package restyles
//
// The package is staged first as the app stages it (stadium/skin.h): validated as a unit, under its folder's name,
// and held to its pin. A package the app would reject is not baked, and its issues are printed.
//
// A check passes when every file is byte for byte the same, or, with --tolerance T, when a file's geometry and floats
// lie within T relative of the committed ones (another platform's maths library); it fails on anything else, including
// a missing file or a .glb no recipe makes any more, and lists each file's verdict.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/bake.h"
#include "stadium/skin.h"

/// The mascots' bake: written into dir, or checked against it.
static int bake_mascots(bool check, float tolerance, const char *dir) {
    char error[512];
    sc_bake b;
    if (!sc_bake_mascots(&b, error, sizeof error)) {
        fprintf(stderr, "stadium-bake: %s\n", error);
        return 1;
    }
    int status = 0;
    if (check) {
        sc_bake_check c;
        sc_bake_compare(&b, dir, tolerance, &c);
        fputs(c.report, stdout);
        bool failed = c.different || c.missing || c.extra;
        printf("%s mascots: %d same, %d close, %d different, %d missing, %d extra\n", failed ? "FAIL" : "ok", c.same, c.close, c.different, c.missing,
               c.extra);
        status = failed ? 1 : 0;
    } else if (!sc_bake_write(&b, dir, error, sizeof error)) {
        fprintf(stderr, "stadium-bake: %s\n", error);
        status = 1;
    } else {
        for (int i = 0; i < b.count; i++) {
            printf("%-26s %8zu bytes %7u vertices %7u triangles  %s\n", b.assets[i].file, b.assets[i].size, b.assets[i].vertices, b.assets[i].triangles,
                   b.assets[i].sha256);
        }
        printf("mascots: %d assets -> %s\n", b.count, dir);
    }
    sc_bake_free(&b);
    return status;
}

int main(int argc, char **argv) {
    bool check = false, mascots = false;
    float tolerance = 0;
    const char *paths[2] = {NULL, NULL};
    int n = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0) {
            check = true;
        } else if (strcmp(argv[i], "--mascots") == 0) {
            mascots = true;
        } else if (strcmp(argv[i], "--tolerance") == 0 && i + 1 < argc) {
            tolerance = strtof(argv[++i], NULL);
        } else if (n < 2 && argv[i][0] != '-') {
            paths[n++] = argv[i];
        } else {
            n = 3;
            break;
        }
    }
    if (n != (mascots ? 1 : 2)) {
        fprintf(stderr, "usage: stadium-bake [--check [--tolerance T]] PACKAGE_DIR ASSET_DIR\n"
                        "       stadium-bake [--check [--tolerance T]] --mascots ASSET_DIR\n");
        return 2;
    }
    char error[512];
    if (mascots) {
        return bake_mascots(check, tolerance, paths[0]);
    }
    // SkinLibrary.stage: the whole package, or nothing.
    sc_skin_source source;
    sc_skin_directory(&source, paths[0]);
    sc_skin_rejection rejection;
    sc_skin *skin = sc_skin_stage(NULL, source.label, &sc_skin_budget_phone, &source, &rejection);
    sc_skin_source_free(&source);
    if (!skin) {
        char *why = sc_skin_rejection_describe(&rejection);
        fprintf(stderr, "stadium-bake: %s: %s\n", paths[0], why);
        free(why);
        sc_skin_rejection_free(&rejection);
        return 1;
    }
    sc_skin_free(skin);
    sc_package *p = sc_package_load(paths[0], error, sizeof error);
    if (!p) {
        fprintf(stderr, "stadium-bake: %s\n", error);
        return 1;
    }
    sc_bake b;
    if (!sc_bake_package(p, &b, error, sizeof error)) {
        fprintf(stderr, "stadium-bake: %s\n", error);
        sc_package_free(p);
        return 1;
    }
    int status = 0;
    if (check) {
        sc_bake_check c;
        sc_bake_compare(&b, paths[1], tolerance, &c);
        fputs(c.report, stdout);
        bool failed = c.different || c.missing || c.extra;
        printf("%s %s revision %d (%s): %d same, %d close, %d different, %d missing, %d extra\n", failed ? "FAIL" : "ok", sc_package_id(p),
               sc_package_revision(p), sc_package_digest(p), c.same, c.close, c.different, c.missing, c.extra);
        status = failed ? 1 : 0;
    } else if (!sc_bake_write(&b, paths[1], error, sizeof error)) {
        fprintf(stderr, "stadium-bake: %s\n", error);
        status = 1;
    } else {
        unsigned total = 0;
        for (int i = 0; i < b.count; i++) {
            printf("%-26s %8zu bytes %7u vertices %7u triangles  %s\n", b.assets[i].file, b.assets[i].size, b.assets[i].vertices, b.assets[i].triangles,
                   b.assets[i].sha256);
            total += (unsigned)b.assets[i].size;
        }
        printf("%s revision %d (%s): %d assets, %u bytes -> %s\n", sc_package_id(p), sc_package_revision(p), sc_package_digest(p), b.count, total, paths[1]);
    }
    sc_bake_free(&b);
    sc_package_free(p);
    return status;
}

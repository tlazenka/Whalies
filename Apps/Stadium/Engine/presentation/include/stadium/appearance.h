// The package a ride shows, and the one the next game will (milestone 6a, skin switching): StadiumSession's skin
// state (skinStaging, pendingSkin, chooseSkin, reset(applyPendingSkin:), playAgain, retrySkin), SkinLibrary's staging
// with its fallback to Field for the baked packages a front end draws (Apps/Stadium/Assets/<id>), and SkinPreference's
// remembered choice, in a file.
//
// A baked package stands for its skin package: the bake staged and validated that package as the app does, and
// recorded its id, revision and digest and every file it wrote. Staging a baked package checks that record against the
// pins and every file against its record, and reads the cast its bake recorded; a front end then loads the art.
// Staging takes a few hundredths of a second, so it waits for the next game, as the app's does when its background load
// has not finished: there is no background load, and so no late one to discard (DD-ENG-72).

#ifndef STADIUM_APPEARANCE_H
#define STADIUM_APPEARANCE_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/cast.h"
#include "stadium/session.h"
#include "stadium/skin.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The baked package's manifest, in its folder.
#define SC_APPEARANCE_MANIFEST "assets.json"

/// A baked package staged for a ride: its identity as its bake recorded it, its folder, and its cast, board looks
/// and audio recipes (sc_cast_package_read).
typedef struct sc_appearance_package {
    char id[65];
    int64_t revision;
    char digest[65];
    char dir[1024];
    sc_cast_package cast;
} sc_appearance_package;

/// SkinLibrary.stage for a baked package: <root>/<id>/assets.json read strictly, every file it lists present with its
/// recorded size and SHA-256, its cast readable (each issue found, in the manifest's order); then its id the folder's
/// (badIdentity) and, at the pinned revision, the pinned digest (badDigest). An id with no pin is no bundled package.
/// NULL with the rejection (which the caller frees) otherwise.
sc_appearance_package *sc_appearance_stage(const char *root, const char *id, sc_skin_rejection *rejection);
void sc_appearance_package_free(sc_appearance_package *p);

/// SkinStaging for baked packages: the staged package (NULL if none could be), the id asked for and every rejected
/// candidate.
typedef struct sc_appearance_staging {
    sc_appearance_package *package;
    char requested[65];
    int failure_count;
    sc_skin_rejection failures[2];
} sc_appearance_staging;

/// SkinLibrary.stageWithFallback: the chosen package, else Field, else nothing, never a partial mix.
void sc_appearance_stage_with_fallback(const char *root, const char *id, sc_appearance_staging *out);
/// SkinStaging.fellBack: a package was staged, but not the one asked for.
bool sc_appearance_fell_back(const sc_appearance_staging *s);
void sc_appearance_staging_free(sc_appearance_staging *s);

/// StadiumSession's skin state: the active package stays for the whole game; a choice waits for the next new one.
typedef struct sc_appearance {
    /// The baked packages' folder, and the file a choice is remembered in ("" for none, as tests use).
    char root[1024], preferences[1024];
    /// skinStaging: the active package, or none and why.
    sc_appearance_staging staging;
    /// pendingSkin: the next new game's package.
    char pending[65];
} sc_appearance;

/// StadiumSession.init(skin:): the requested package staged with its fallback; the pending choice is the package
/// staged, else the request. A folder or file name longer than its field is none.
void sc_appearance_init(sc_appearance *a, const char *root, const char *requested, const char *preferences);
void sc_appearance_free(sc_appearance *a);
/// StadiumSession.skin: the active package; NULL when nothing passed, and then the ride never starts.
const sc_appearance_package *sc_appearance_active(const sc_appearance *a);
/// StadiumSession.chooseSkin: the package for the next new game, remembered in the preferences; false, changing
/// nothing, for an id with no pin. The current game keeps its own.
bool sc_appearance_choose(sc_appearance *a, const char *id);
/// The part of StadiumSession.reset(applyPendingSkin: true) that is the package's: a pending choice that is not the
/// active package is staged (with its fallback) and becomes it. Returns whether the package showing changed, which a
/// front end loads.
bool sc_appearance_new_game(sc_appearance *a);
/// StadiumSession.playAgain: a new game on the session with a new seed, taking the pending choice. Returns whether
/// the package showing changed. (sc_session_view_resized's new game keeps the package, as viewResized's does.)
bool sc_appearance_play_again(sc_appearance *a, sc_session *s, int64_t seed);
/// StadiumSession.retrySkin: the pending choice staged again (after nothing passed), the game kept. Returns whether
/// the package showing changed.
bool sc_appearance_retry(sc_appearance *a);
/// A package that staged but whose art a front end could not load is a failed candidate: its failure is kept (its id
/// and revision, unreadable with the reason) and, as stageWithFallback falls back, Field is staged in its place unless
/// it was Field. Returns whether a package is staged for the front end to load; otherwise none shows, and the
/// failures are the recovery screen's.
bool sc_appearance_unloadable(sc_appearance *a, const char *reason);

// MARK: SkinPreference

/// Where the app keeps the choice (UserDefaults' key), here a key of a JSON object in the preferences file.
#define SC_SKIN_PREFERENCE_KEY "com.muttniks.stadium.skin"

/// SkinPreference.load: the remembered id if it has a pin, else SkinLibrary.defaultID (no file, or one that does not
/// read, remembers nothing).
void sc_skin_preference_load(const char *path, char out[65]);
/// SkinPreference.save: an id with a pin, into the file (its folders made, its other keys kept); false for an id with
/// no pin, or a file that cannot be written.
bool sc_skin_preference_save(const char *path, const char *id);

#ifdef __cplusplus
}
#endif

#endif

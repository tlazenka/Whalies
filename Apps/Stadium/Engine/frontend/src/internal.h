// Shared by the front end's sources: the art as raylib meshes lit on the CPU (frontend.c), and the people (people.c).

#ifndef STADIUM_FRONTEND_INTERNAL_H
#define STADIUM_FRONTEND_INTERNAL_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#include "raylib.h"
#include "stadium/frontend.h"
#include "stadium/cast.h"
#include "stadium/glb.h"

/// Four-bar loops at 110 BPM. Fourteen bars per song (56 beats, about 30.55 seconds).
#define FE_MUSIC_TRACKS 7
#define FE_MUSIC_FRAMES ((16 * 60 * SC_AUDIO_RATE + 55) / 110)
#define FE_SONG_FRAMES ((56 * 60 * SC_AUDIO_RATE + 55) / 110)
#define FE_SINE_SIZE 2048

typedef struct fe_playlist {
    int order[FE_MUSIC_TRACKS], index, held_until;
    struct fe_organ *organ; // Temporary effects state between game ticks.
    size_t note;
    float table[FE_SINE_SIZE + 1];
} fe_playlist;

void fe_playlist_init(fe_playlist *p);
bool fe_load_music(sc_audio *audio, fe_playlist *p);
/// Render one note or effects block per call, then balance the loop and return true when it can be published.
bool fe_prepare_music(fe_playlist *p, float *samples);

/// The camera's near and far planes, metres: near enough for the eyes' view of the row in front, far enough for the
/// city beyond the stands (doubles, as rlSetClipPlanes takes them).
#define FE_NEAR_PLANE 0.05
#define FE_FAR_PLANE 4000.0

/// A primitive as a raylib mesh, with its material's paint and how it is lit.
typedef struct fe_mesh {
    Mesh mesh;
    /// The paint, sRGB, and the material's alpha (glass is 0.42).
    float srgb[3], alpha;
    bool unlit, sky_fill;
    /// The light and opacity the colours were last computed for.
    bool lit_valid;
    float lit[3], lit_opacity;
} fe_mesh;

typedef struct fe_node {
    char name[48];
    int first, count;
} fe_node;

/// One .glb: its primitives as meshes, in node order (the root node's first), placed at rest by their nodes.
typedef struct fe_art {
    bool loaded;
    int mesh_count, mesh_capacity;
    fe_mesh *meshes;
    int node_count;
    fe_node nodes[8];
    /// Field's static art is double-sided: drawn with culling off and lit on both faces.
    bool double_sided;
    /// The paint's largest extent at rest, metres.
    float extent;
} fe_art;

unsigned char *fe_read_file(const char *path, size_t *size);
float fe_to_srgb(float linear);
/// A node's own transform as a frame: translation, then rotation, then scale.
sc_frame fe_node_frame(const sc_json *node);
/// Reads one file of art with the engine's own reader and uploads each primitive as a mesh with a colour buffer.
bool fe_art_load(fe_art *a, const char *dir, const char *name, bool dynamic, fc_fitting *fitting, char *error, size_t size);
void fe_art_unload(fe_art *a);
/// Sky fill on Field's moving subjects. Keep the original diffuse response for the validation skin,
/// static venue and ball. The fill is strongest in shade and vanishes at full sunlight.
static inline float fe_diffuse(float dot, bool two_sided, bool fill) {
    float light = two_sided ? fabsf(dot) : fmaxf(0, dot);
    return fill ? 0.67f + 0.33f * light : 0.42f + 0.58f * light;
}

/// A mesh's colours for a light given in its own frame (unit, toward the sun) and an opacity.
void fe_light_mesh(fe_mesh *m, sc_v3f l, float opacity, bool two_sided);
Matrix fe_frame_matrix(const sc_frame *f);
/// The sun in a frame's own axes (they are a rotation).
sc_v3f fe_light_in(const sc_frame *f, sc_v3f l);
/// Draws a node's meshes (or the whole art for node -1) in a frame: the opaque ones on pass 0, the translucent on 1.
void fe_draw_art(fe_art *a, int node, const sc_frame *frame, float opacity, int pass, sc_v3f sun, Material material);

// MARK: The wear (wear.c)

typedef struct fe_wear fe_wear;

/// Loads the package's wear look (wear.glb's paints, and what fc_build_wear reads for a constructed package). NULL with
/// the reason on failure.
fe_wear *fe_wear_load(const char *package_dir, bool constructed, char *error, size_t size);
void fe_wear_unload(fe_wear *w);
/// Rebuilds every tile whose version changed since it was built, and every tile for a new game.
void fe_wear_update(fe_wear *w, const sc_session *s, sc_v3f sun);
void fe_wear_draw(const fe_wear *w, Material material);
/// The triangles the wear draws now.
int fe_wear_triangles(const fe_wear *w);

// MARK: The overlays (overlays.c)

#include "stadium/access.h"
#include "stadium/field_cast.h"

/// The menu's sections, as the app's hidden TopBar menu lists them, in a panel whose top left is at (x, y) pixels.
void fe_draw_menu(const sc_session *s, const sc_frontend_options *o, float x, float y, const char *package_name);
/// The most lines the menu has (five of the tally at most).
#define FE_MENU_LINES 20
/// The loaded package's name as the menu shows it.
const char *fe_package_name(const sc_frontend *f);

/// VoiceOver's element for the ride, and the last announcement with the tick it was made.
typedef struct fe_caption {
    uint64_t game;
    bool on;
    sc_access access;
    char announcement[96];
    int announced_tick;
} fe_caption;

/// Refreshes the label and actions for the session's tick; `on` stands for a running screen reader.
void fe_caption_update(fe_caption *c, const sc_session *s, bool on);
/// The caption bar at the foot of the view: an announcement for two seconds, the label and the actions with their keys.
void fe_caption_draw(const fe_caption *c, const sc_session *s, const sc_frontend_options *o);

// MARK: The people (people.c)

typedef struct fe_people fe_people;

/// Loads a package's people, their supports, the seating's parts and the props they hold or play with. NULL with the
/// reason on failure.
fe_people *fe_people_load(const char *package_dir, bool constructed, char *error, size_t size);
void fe_people_unload(fe_people *p);
/// Brings the people to the session's tick: recasts and reseats them for a new game, poses whoever changed, and switches
/// each one's detail by its size in the picture.
void fe_people_update(fe_people *p, const sc_session *s, const sc_pinhole *camera, float view_pixels, sc_v3f sun, bool reduced_motion);
/// Draws the seating, the spectators and neighbours, the athletes, the ball, the collectible and the phone.
void fe_people_draw(fe_people *p, sc_v3f sun, Material material);
/// The people cast for the session's game (recast first for a new game), for the board's close-ups.
const sc_people *fe_people_cast_for(fe_people *p, const sc_session *s, sc_v3f sun);
/// The package's cast and looks.
const sc_cast_package *fe_people_package(const fe_people *p);
/// The athletes cast for the current game (NULL before the first), which field coverage draws.
const sc_field_cast *fe_people_field(const fe_people *p);

/// The front end's package cast and looks (frontend.c); NULL for a package without people.
const sc_cast_package *fe_frontend_cast(const sc_frontend *f);

#endif

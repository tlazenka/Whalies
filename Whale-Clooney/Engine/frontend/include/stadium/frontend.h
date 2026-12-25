// The raylib front end (milestone 3a): the ride drawn on the C core with the baked .glb art, as StadiumKit's ride view
// composes it (RideView): the RealityKit scene from the session's camera, the board's face over it, the bubbles over
// both, and the top bar. One package's art and the mascots are loaded; the session (stadium/session.h) supplies
// everything else, so the same frame comes from the same snapshot whatever the renderer.
//
// Lighting: raylib's software renderer has no shaders, so the front end lights on the CPU as the review previews do:
// each vertex's colour is its material's paint (sRGB) times ambient plus the package's sun, recomputed for a moving
// piece as its frame turns. Unlit materials keep their paint. Field's static art is double-sided (culling off, lit on
// both faces); Revision 1 art and the mascots are culled, as RealityKit's SimpleMaterial draws them.
//
// Milestones 3b to 3d brought the people, the fans' deliveries and the board's coverage of them; 4b the turf's wear,
// the menu as the app's hidden menu lists it, and a caption of what VoiceOver reads; 5a the board's other programmes
// and its overlays (the result strip, the home badge and the balk's caption); 5b the fan's phone over the ride, his
// hands and his finger, with a placeholder on its screen and its Done (stadium/phone.h takes the touches on it); 5d the
// sound, StadiumAudio's players mixed on raylib's audio device (sc_frontend_sound). In the Whaley quadrant the face
// shows a construction sign, as the phone does (Assets/phone). Not yet: the phone's feed and Wrapped, and the water
// (both deferred).

#ifndef STADIUM_FRONTEND_H
#define STADIUM_FRONTEND_H

#include <stdbool.h>
#include <stddef.h>

#include "raylib.h"
#include "stadium/appearance.h"
#include "stadium/audio.h"
#include "stadium/session.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sc_frontend sc_frontend;

typedef struct sc_frontend_options {
    /// Render pixels per view point; 1 for a window whose pixels are its points.
    float pixel_scale;
    /// Points at the top of the view under a system bar: the top bar sits below them.
    float safe_top;
    /// Stills the aiming ring's pulse and turn (chapter 32).
    bool reduced_motion;
    /// Lists the menu under the top bar (the app keeps its menu hidden): the tally, the debug level and Static, the
    /// appearance for the next game and the package showing, and Play again and the Sound (the session's
    /// audio_output).
    bool show_tally;
    /// The menu's Appearance for the next game: the display name of the pending choice (sc_appearance.pending); NULL
    /// names the package showing.
    const char *appearance_next;
    /// Shows what VoiceOver reads for the ride and the actions it offers, with their keys, and announces each settled
    /// reveal as a running screen reader would.
    bool show_captions;
} sc_frontend_options;

/// The defaults: one pixel a point, no safe area, full motion, no menu, no caption.
sc_frontend_options sc_frontend_options_default(void);

/// Loads a package's ride art (Whale-Clooney/Assets/<package>) and the mascots (Whale-Clooney/Assets/mascots). Needs a
/// raylib window (any platform, PLATFORM_MEMORY included). NULL with the reason on failure.
sc_frontend *sc_frontend_load(const char *package_dir, const char *mascots_dir, char *error, size_t size);
void sc_frontend_unload(sc_frontend *f);
/// Whether the package is Field r2's constructed art (else the Revision 1 construction).
bool sc_frontend_constructed(const sc_frontend *f);

/// Renders what the frame needs off-screen (the board's face); call before BeginDrawing.
void sc_frontend_prepare(sc_frontend *f, const sc_session *s, const sc_frontend_options *o);
/// Draws the ride into the frame being drawn (between BeginDrawing and EndDrawing), over the whole target.
void sc_frontend_draw(sc_frontend *f, const sc_session *s, const sc_frontend_options *o);

/// The frame being drawn as an RGBA image (call before EndDrawing), in reading order on every renderer.
Image sc_frontend_capture(void);
/// The board's face as the last sc_frontend_prepare painted it on the CPU, 480 by 270 RGBA (straight alpha) in reading
/// order: the programme's picture (the crew's close-up, or the fan's, the ball's, the pitcher's or the infield's
/// coverage or the construction sign) with its overlays. Unload it with UnloadImage.
Image sc_frontend_face(const sc_frontend *f);

// MARK: The sound (milestone 5d)

/// The package's sound palette (AudioPalette(skin:)) from the audio recipes its bake recorded; the baseline for a
/// package without people, whose cast the front end does not read.
sc_audio_palette sc_frontend_palette(const sc_frontend *f);

/// The ride's sound on raylib's audio device: StadiumAudio's players (stadium/audio.h) mixed into one stereo stream at
/// 44.1 kHz, which raylib converts to the device's rate, at unit gain. The default device opens when the Sound is first
/// on, once the mixer has made its sounds, so the device never waits on them; without a device the ride is silent.
/// Every call takes NULL and does nothing. Needs no window.
typedef struct sc_frontend_sound sc_frontend_sound;

/// Shuffle the compiled music loops for this launch. Open the device unless Sound is Off.
sc_frontend_sound *sc_frontend_sound_open(const sc_audio_palette *palette, int output);
void sc_frontend_sound_close(sc_frontend_sound *snd);
/// Whether the device is open and the mixer plays on it.
bool sc_frontend_sound_playing(const sc_frontend_sound *snd);
/// The menu's Sound (StadiumSession.audioOutput): Off silences everything; on opens the device if it is not open.
void sc_frontend_sound_output(sc_frontend_sound *snd, int output);
/// StadiumSession.voices, after each tick: the listener, the beeping fan, the crowd, the music and the tick's cues.
void sc_frontend_sound_voices(sc_frontend_sound *snd, const sc_session *s);
/// StadiumSession.stop's silence, as a new game starts.
void sc_frontend_sound_silence(sc_frontend_sound *snd);
/// StadiumAudio.palette: a new package's palette, which its players take as they next schedule a sound.
void sc_frontend_sound_palette(sc_frontend_sound *snd, const sc_audio_palette *palette);

/// The menu's lines as the frame draws them (sc_frontend_options.show_tally), each ended by a newline, into out;
/// returns how many there are.
int sc_frontend_menu_text(const sc_frontend *f, const sc_session *s, const sc_frontend_options *o, char *out, size_t size);

// MARK: The recovery screen (milestone 6a)

/// When no appearance loads, show a brief error and Retry on the splash blue. The caller writes package
/// diagnostics to the console. Rendering and hit testing use the same layout regardless of the staging details.
void sc_frontend_draw_recovery(const sc_appearance_staging *staging, const sc_frontend_options *o);
/// Whether a point (in view points) is on Retry.
bool sc_frontend_recovery_try_again_at(const sc_appearance_staging *staging, const sc_frontend_options *o, float x, float y);

#ifdef __cplusplus
}
#endif

#endif

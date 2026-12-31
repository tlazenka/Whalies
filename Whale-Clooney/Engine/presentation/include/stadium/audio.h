// The ride's sound (milestone 5d): StadiumAudio (Model/StadiumAudio.swift) and a package's AudioPalette
// (Model/AudioPalette.swift), ported with no audio device. The cue table, the groove and every sound StadiumAudio
// synthesizes are ported sample by sample in Double, as the Swift computes them. The players the app connects in
// AVAudioEngine (the crowd's bed, the groove behind a varispeed, four cue players taken in turn, and a beeper at each
// beeping fan's head in an environment node) become a mixer in plain arithmetic that renders stereo frames for a front
// end to hand its audio device: the same sounds, scheduled as the app schedules them, at the same volumes, with the
// environment node's inverse distance model. The mixer pans a beeper by equal power whatever the output (the app's
// headphones use HRTF), leaves out the environment's reverb, sends the other players to both channels at full level,
// and reads the groove at the varispeed's rate by linear interpolation.
//
// StadiumSession.voices is sc_audio_voices: after each tick, the listener at the camera, the live incident's fan
// beeping at his head, the crowd cheering while a successful result shows, the groove on the beat, and the tick's cues.
// A front end can substitute a loop or a rotation of loops for the beat slices before starting the mixer.
// The session itself counts the cues (sc_session.cues_voiced), as the app's inspection count does.

#ifndef STADIUM_AUDIO_H
#define STADIUM_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/json.h"
#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The sounds' format: mono at 44.1 kHz.
#define SC_AUDIO_RATE 44100

/// AudioOutput: the menu's Sound.
typedef enum sc_audio_output { SC_AUDIO_HEADPHONES, SC_AUDIO_SPEAKERS, SC_AUDIO_OFF, SC_AUDIO_OUTPUTS } sc_audio_output;
extern const char *const sc_audio_output_names[SC_AUDIO_OUTPUTS];

/// StadiumAudio.Cue, in its order.
typedef enum sc_cue {
    SC_CUE_BLOOP,
    SC_CUE_SWELL,
    SC_CUE_POP,
    SC_CUE_BOING,
    SC_CUE_BOING_ON_BEAT,
    SC_CUE_LOCK,
    SC_CUE_HOT_DOG,
    SC_CUE_BUN,
    SC_CUE_MUSTARD,
    SC_CUE_CHEER,
    SC_CUE_GROAN,
    SC_CUES
} sc_cue;
extern const char *const sc_cue_names[SC_CUES];

/// StadiumAudio.cues: one tick's cues from the ride's events, in their order (chapter 08's sound table); a bubble the
/// native game popped is left to its host, which plays that pop. Writes at most `cap` (none for a NULL `out`) and
/// returns the count.
int sc_audio_cues(const sc_ride_event *events, int count, const sc_whaley_event *native, int native_count, int *out, int cap);

// MARK: The groove

/// Groove: the line's own tempo and its 32 sixteenths, the drums on them, and the bass line.
#define SC_GROOVE_TEMPO 90.0
#define SC_GROOVE_STEPS 32
#define SC_GROOVE_BEATS 8
#define SC_GROOVE_NOTES 16
extern const int sc_groove_kicks[9], sc_groove_snares[4], sc_groove_ghosts[2];
/// A bass note: its sixteenth, its length in sixteenths and its frequency.
typedef struct sc_groove_note {
    int step, length;
    double hz;
} sc_groove_note;
extern const sc_groove_note sc_groove_bass[SC_GROOVE_NOTES];

/// Groove.rate: the varispeed's rate for a tempo, 0.25 to 4.
float sc_groove_rate(double bpm);
/// Groove.segment: the beat's slice of the two bars.
int sc_groove_segment(int64_t beat);

// MARK: The palette

/// The audio roles (SkinRole's audio cases).
typedef enum sc_audio_role {
    SC_AUDIO_BEAT,
    SC_AUDIO_CROWD,
    SC_AUDIO_REQUEST,
    SC_AUDIO_CONTACT,
    SC_AUDIO_DECISION,
    SC_AUDIO_ACTIVITY,
    SC_AUDIO_ROLES
} sc_audio_role;
/// Their raw values, the manifest's keys ("audio.beat", ...).
extern const char *const sc_audio_role_names[SC_AUDIO_ROLES];

/// AudioPalette.Wave.
typedef enum sc_audio_wave { SC_WAVE_BASELINE, SC_WAVE_SQUARE, SC_WAVE_TRIANGLE } sc_audio_wave;

/// AudioPalette.reference: Field's pitch (MIDI) and level for each role, which are the baseline cues' own.
extern const double sc_audio_reference_pitch[SC_AUDIO_ROLES], sc_audio_reference_level[SC_AUDIO_ROLES];

/// What AudioPalette reads from a role's recipe: whether the package has one, its pitch and level as
/// SkinRecipe.number reads them (Float, the reference where the recipe has no finite number), and its voice
/// (SkinRecipe.string, "" without one).
typedef struct sc_audio_recipe {
    bool present;
    float pitch, level;
    char voice[24];
} sc_audio_recipe;

/// The recipe AudioPalette reads for a role from its parameters (a recipe's "parameters" object, or NULL).
sc_audio_recipe sc_audio_recipe_read(int role, const sc_json *parameters);

/// AudioPalette: each role's voice, and its frequency and level against the baseline cue (1 for the baseline's own).
typedef struct sc_audio_palette {
    int waves[SC_AUDIO_ROLES];
    double ratios[SC_AUDIO_ROLES], levels[SC_AUDIO_ROLES];
} sc_audio_palette;

/// AudioPalette.baseline: Field's cues as approved.
sc_audio_palette sc_audio_palette_baseline(void);
/// AudioPalette(skin:): from a package's audio recipes.
sc_audio_palette sc_audio_palette_make(const sc_audio_recipe recipes[SC_AUDIO_ROLES]);
bool sc_audio_palette_is_baseline(const sc_audio_palette *p);
bool sc_audio_palette_equal(const sc_audio_palette *a, const sc_audio_palette *b);
/// AudioPalette.tone: a role's voice after a number of cycles; `baseline` is the approved cue's own waveform, given the
/// cycles unchanged.
double sc_audio_tone(const sc_audio_palette *p, double cycles, int role, double (*baseline)(double cycles));

// MARK: The sounds

/// A synthesized sound: mono samples at SC_AUDIO_RATE.
typedef struct sc_audio_buffer {
    int frames;
    float *samples;
} sc_audio_buffer;

void sc_audio_buffer_free(sc_audio_buffer *b);
/// StadiumAudio.beep: a fan's request, two square bursts in a second.
bool sc_audio_beep(const sc_audio_palette *p, sc_audio_buffer *out);
/// StadiumAudio.crowd: four seconds of the crowd's low noise, swelling.
bool sc_audio_crowd(sc_audio_buffer *out);
/// StadiumAudio.groove: two bars rendered, the second pass sliced into its eight beats.
bool sc_audio_groove(const sc_audio_palette *p, sc_audio_buffer out[SC_GROOVE_BEATS]);
/// StadiumAudio.cue: a cue's sound in the palette's voices.
bool sc_audio_cue(int cue, const sc_audio_palette *p, sc_audio_buffer *out);

// MARK: The players

/// The players' volumes (the cue players', the groove's, a beeper's), the crowd bed's share of its level and its most
/// change a tick, and how many cue players take turns.
#define SC_AUDIO_CUE_VOLUME 0.7f
#define SC_AUDIO_GROOVE_VOLUME 0.55f
#define SC_AUDIO_BEEPER_VOLUME 0.8f
#define SC_AUDIO_CROWD_SHARE 0.55f
#define SC_AUDIO_CROWD_STEP 0.05f
#define SC_AUDIO_CUE_PLAYERS 4
/// The environment node's inverse distance model: full volume to the front row, no further fall past 150 m.
#define SC_AUDIO_REFERENCE_DISTANCE 10.0f
#define SC_AUDIO_MAXIMUM_DISTANCE 150.0f
#define SC_AUDIO_ROLLOFF 0.7f
/// Beepers the mixer keeps (the app keeps one a figure; one figure beeps at a time).
#define SC_AUDIO_BEEPERS 16

/// A sound a player has scheduled: an AVAudioPCMBuffer, which a player keeps while it has it, so a palette's new
/// sounds reach a player only when it schedules again.
typedef struct sc_audio_sound {
    int refs, frames;
    float *samples;
} sc_audio_sound;

/// An AVAudioPlayerNode: its scheduled sound, how far it has played it, and whether it plays it and loops it.
typedef struct sc_audio_voice {
    sc_audio_sound *sound;
    double position;
    bool playing, looping;
} sc_audio_voice;

/// A beeper: a figure's spatial player, at his head.
typedef struct sc_audio_beeper {
    bool used;
    int figure;
    sc_v3f at;
    sc_audio_voice voice;
} sc_audio_beeper;

/// A second loop of the same length. The producer may fill next while ready is false.
/// Publish it by setting ready under the mixer lock. Only the mixer swaps the pointers and clears ready.
typedef struct sc_audio_rotation {
    float *next;
    int duration, remaining;
    int gap_remaining;  ///< Silent music frames before the next downbeat. Other voices keep playing.
    bool ready;
} sc_audio_rotation;

/// StadiumAudio: its output and palette, the sounds once it has started, and its players. A front end that renders on
/// another thread holds one lock round every call (sc_audio_render included).
typedef struct sc_audio {
    int output;
    sc_audio_palette palette;
    bool started;
    sc_audio_sound *beep, *crowd, *groove[SC_GROOVE_BEATS], *cues[SC_CUES];
    /// Optional music for the whole session, independent of the package's palette.
    sc_audio_sound *music;
    sc_audio_rotation rotation;
    /// The listener (environment.listenerPosition) and the level direction he faces.
    sc_v3f listener, forward;
    /// The crowd's bed, looping from the start at its volume.
    float crowd_volume;
    sc_audio_voice crowd_player;
    /// The groove player and the varispeed's rate.
    sc_audio_voice groove_player;
    float groove_rate;
    /// The music and the groove go on, and nobody hears them (sc_audio_mute_music).
    bool music_muted;
    sc_audio_voice cue_players[SC_AUDIO_CUE_PLAYERS];
    int next_cue;
    sc_audio_beeper beepers[SC_AUDIO_BEEPERS];
} sc_audio;

/// A StadiumAudio not yet started: headphones, the baseline palette.
void sc_audio_init(sc_audio *a);
void sc_audio_free(sc_audio *a);
/// Before starting, copy a mono loop at SC_AUDIO_RATE. The first active tick plays it at its original speed.
/// Returns false on invalid input, allocation failure or an already started mixer, leaving the choice unchanged.
bool sc_audio_set_music(sc_audio *a, const float *samples, int frames);
/// Before starting, set the playing time in frames per song. A five-second gap follows each song.
/// On failure the first loop still plays.
bool sc_audio_rotate_music(sc_audio *a, int duration);
/// StadiumAudio.startIfNeeded: makes the sounds (one that cannot be made is none, and its player stays silent) and
/// starts the crowd's loop, silent, and the groove player, once; true when started. The first call that plays starts
/// it; a front end may start it before its device asks for frames, so that making the sounds never holds the device up.
bool sc_audio_start(sc_audio *a);
/// StadiumAudio.palette: a package's; once started a change makes the palette's sounds again, which each player takes
/// when it next schedules one, and queues no cue.
void sc_audio_set_palette(sc_audio *a, const sc_audio_palette *p);
/// StadiumAudio.output: Off silences every player.
void sc_audio_set_output(sc_audio *a, int output);
/// Takes the music and the groove out of the mix. They go on from where they would be, and all other players are heard.
void sc_audio_mute_music(sc_audio *a, bool muted);
/// StadiumAudio.update: the listener, and the crowd's bed a step toward its volume.
void sc_audio_update(sc_audio *a, sc_v3f listener, sc_v3f facing, float crowd);
/// StadiumAudio.beeps: each beeping figure's beeper looping at his head, every other one stopped.
void sc_audio_beeps(sc_audio *a, sc_v3f listener, sc_v3f facing, const int *figures, const sc_v3f *heads, int count);
/// Start the chosen loop if silent. Without one, use StadiumAudio.groove's tempo and interrupting beat slices.
void sc_audio_groove_at(sc_audio *a, double bpm, bool on_beat, int64_t beat);
/// StadiumAudio.cue: the cue on the next cue player, which stops what it played.
void sc_audio_play_cue(sc_audio *a, int cue);
/// StadiumAudio.silence: the beepers, the cue players and the groove stopped, and the crowd's bed down.
void sc_audio_silence(sc_audio *a);

/// StadiumSession.voices, after a tick.
struct sc_session;
void sc_audio_voices(sc_audio *a, const struct sc_session *s);

/// The environment node's inverse distance model: a source's gain at a distance, clamped to the reference and maximum
/// distances.
float sc_audio_distance_gain(float distance);
/// Equal-power panning as the Web Audio API specifies its "equalpower" panner: the source's azimuth from a listener
/// facing `forward` (y up), folded from behind to the front, sets the left and right gains.
void sc_audio_pan(sc_v3f listener, sc_v3f forward, sc_v3f source, float *left, float *right);
/// Mixes `frames` stereo frames (left and right interleaved) from the players' state, and moves the players on as the
/// main mixer pulls them: the crowd, the groove at the varispeed's rate, the cue players at their volume, and each
/// beeper at its volume, distance and pan; clipped to -1...1. Silence until started.
void sc_audio_render(sc_audio *a, float *out, int frames);

#ifdef __cplusplus
}
#endif

#endif

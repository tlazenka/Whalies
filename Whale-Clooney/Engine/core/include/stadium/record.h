// JSON recordings: StadiumRecording (Swift version 6 and raylib versions 7 through 9) with its parameters and sparse inputs, the kart's
// Recording and BallgameParameters. Decoding follows Swift's synthesized Codable: unknown keys are ignored, missing
// required keys are an error, and optional input fields may be absent. Encoding writes sorted keys.

#ifndef STADIUM_RECORD_H
#define STADIUM_RECORD_H

#include "stadium/ballgame.h"
#include "stadium/game.h"
#include "stadium/json.h"
#include "stadium/kart.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Stadium

/// The Swift controls use the version 6 draw. Version 7 records raylib's request probability.
/// Version 8 suspends requests during pitcher views. Version 9 protects the three-second balk display.
#define SC_RECORDING_VERSION_SWIFT 6
#define SC_RECORDING_VERSION_ODDS 7
#define SC_RECORDING_VERSION_PITCHER 8
#define SC_RECORDING_VERSION 9

static inline int sc_recording_version(const sc_stadium_parameters *p) {
    if (p->ride.alarm.protect_balk) {
        return SC_RECORDING_VERSION;
    }
    if (p->ride.alarm.quiet_in_pitcher_view) {
        return SC_RECORDING_VERSION_PITCHER;
    }
    return p->crowd.hot_dog_percent == SC_V6_HOT_DOG_PERCENT ? SC_RECORDING_VERSION_SWIFT : SC_RECORDING_VERSION_ODDS;
}

typedef struct sc_recording {
    int version;
    sc_stadium_parameters parameters;
    int count;
    sc_input *inputs;
} sc_recording;

bool sc_stadium_parameters_decode(const sc_json *j, sc_stadium_parameters *out, char *error, size_t size);
sc_json *sc_stadium_parameters_encode(const sc_stadium_parameters *p);
/// Equal as Swift's StadiumParameters ==: every field the app reads.
bool sc_stadium_parameters_equal(const sc_stadium_parameters *a, const sc_stadium_parameters *b);

/// Decodes one sparse input; its native frames are allocated and freed with sc_input_free.
bool sc_input_decode(const sc_json *j, sc_input *out, char *error, size_t size);
sc_json *sc_input_encode(const sc_input *in);
void sc_input_free(sc_input *in);
bool sc_input_equal(const sc_input *a, const sc_input *b);
/// A deep copy: the frames and their events are duplicated.
sc_input sc_input_copy(const sc_input *in);

bool sc_recording_decode(const sc_json *j, sc_recording *out, char *error, size_t size);
bool sc_recording_read(const char *path, sc_recording *out, char *error, size_t size);
sc_json *sc_recording_encode(const sc_recording *r);
/// Writes compact JSON with sorted keys, as `stadium --record` does.
bool sc_recording_write(const char *path, const sc_recording *r, char *error, size_t size);
void sc_recording_free(sc_recording *r);
bool sc_recording_equal(const sc_recording *a, const sc_recording *b);

// MARK: Kart

bool sc_kart_parameters_decode(const sc_json *j, sc_kart_parameters *out, char *error, size_t size);
sc_json *sc_kart_parameters_encode(const sc_kart_parameters *p);
bool sc_rope_input_decode(const sc_json *j, sc_rope_input *out, char *error, size_t size);
sc_json *sc_rope_input_encode(const sc_rope_input *in);
bool sc_kart_recording_decode(const sc_json *j, sc_kart_recording *out, char *error, size_t size);
bool sc_kart_recording_read(const char *path, sc_kart_recording *out, char *error, size_t size);
sc_json *sc_kart_recording_encode(const sc_kart_recording *r);
bool sc_kart_recording_write(const char *path, const sc_kart_recording *r, char *error, size_t size);

// MARK: Other parameters

bool sc_stands_decode(const sc_json *j, sc_stands *out, char *error, size_t size);
bool sc_aim_parameters_decode(const sc_json *j, sc_aim_parameters *out, char *error, size_t size);
bool sc_camera_decode(const sc_json *j, sc_camera *out, char *error, size_t size);
bool sc_crowd_parameters_decode(const sc_json *j, sc_crowd_parameters *out, char *error, size_t size);
bool sc_fan_thought_decode(const sc_json *j, sc_fan_thought *out, char *error, size_t size);
/// Missing start fields decode from the first pitch for older parameter files.
bool sc_ballgame_parameters_decode(const sc_json *j, sc_ballgame_parameters *out, char *error, size_t size);

#ifdef __cplusplus
}
#endif

#endif

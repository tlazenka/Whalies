// A play session (milestone 3a): the part of StadiumKit's StadiumSession (Model/StadiumSession.swift) a front end
// without the phone, the audio or the skin menus needs. It owns a game and its latest snapshot, records every input
// it steps with, queues the finger one phase a tick, keeps the picture the first layout gave it, and keeps the
// presentation state the drawing reads: the reticle's film phase, the recent pops, and (milestone 3c) the presenter's
// deliveries and residue and the last shot's flight, and (milestone 4b) the turf's wear and the wheels' track. It
// also runs (milestone 4b) the strokes VoiceOver's actions script: a bounce of a rear wheel, an assisted shot at the
// featured fan and a lift of Whaley on the board; and it keeps the menu's state as the menu shows it. Since milestone
// 5b it keeps the fan's finger on his phone, which touches on the phone's screen move, and since milestone 5d it counts
// the cues each tick sends to the sound (stadium/audio.h plays them in a front end). And it knows whether the bubble that
// somebody holds is over the billboard, which StadiumSession doesn't have (stadium/billboard.h).
//
// The session never reads a clock or draws a random number: a new game's seed comes from the caller, so a front end
// draws it and a test fixes it.

#ifndef STADIUM_SESSION_H
#define STADIUM_SESSION_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/billboard.h"
#include "stadium/deliveries.h"
#include "stadium/phone.h"
#include "stadium/presentation.h"
#include "stadium/record.h"
#include "stadium/script.h"

#ifdef __cplusplus
extern "C" {
#endif

/// A popped bubble's ring, drawn for 12 ticks after the pop.
typedef struct sc_pop {
    int tick;
    double x, y, radius;
} sc_pop;

#define SC_SESSION_POPS 64

/// StadiumSession.Assist: an assisted shot's step through its script, and where its finger is.
typedef struct sc_assist {
    int step;
    sc_fixed x, y;
    bool down;
} sc_assist;

/// StadiumSession.WhaleyAssist: the scripted lift of Whaley, until a tick.
typedef struct sc_whaley_assist {
    sc_whaley_hand hand;
    int until;
    sc_fixed x, y;
    bool down;
} sc_whaley_assist;

/// A player-initiated visit borrows the presentation's phone and camera, leaving the game clock stopped.
typedef struct sc_rule_reader {
    bool active, reduced_motion;
    int tick;
    double scroll;
    sc_interlude_snapshot previous;
} sc_rule_reader;

typedef struct sc_session {
    sc_stadium_parameters parameters;
    sc_game game;
    sc_snapshot snapshot;
    struct sc_jumbotron *jumbotron;
    /// The inputs the game has stepped with, from its first tick, as a recording keeps them.
    int input_count, input_capacity;
    sc_input *inputs;
    /// Counts new games.
    int play_id;
    /// This game's number in the process, from a counter every new game takes the next value of (not the play
    /// count, which starts again in every session): a front end that outlives a session, or meets a new session at
    /// the old one's address, tells a new game from the last by it. Sessions are made on one thread.
    uint64_t serial;
    /// The view the picture is mapped onto, in points.
    float view_w, view_h;
    /// The view profile new games take (stadium/view.h: SC_VIEW_NEW_SESSIONS unless a front end tries the candidate).
    int profile;
    /// Touch phases in order, adjacent moves coalesced; one is consumed each tick.
    int queue_count, queue_capacity;
    sc_finger_input *queue;
    bool finger_down;
    double finger_x, finger_y;
    /// A stroke VoiceOver scripted is in the queue: no finger and no other stroke until it has run.
    bool scripted;
    /// An assisted shot or lift while it runs, or the hand that carries a bubble to the billboard.
    bool has_assist, has_whaley_assist, has_billboard_assist;
    sc_assist assist;
    sc_whaley_assist whaley_assist;
    sc_assist billboard_assist;
    int pending_repeat, pending_parked;
    bool pending_done;
    double film_phase;
    int pop_count;
    sc_pop pops[SC_SESSION_POPS];
    /// StadiumPresenter: this game's deliveries, residue and catches (generation: the play count), and (milestone 4b)
    /// the turf's wear and the wheels' track.
    sc_presenter presenter;
    /// The last fired shot, for Whaley's gaze (StadiumSession.lastFlight).
    sc_flight last_flight;
    /// The fan's finger on his phone (StadiumSession.phoneHand, milestone 5b), started again with each interlude.
    sc_phone_hand phone_hand;
    sc_rule_reader reader;
    sc_billboard billboard;
    /// StadiumSession.cuesVoiced (milestone 5d): the cues this game's ticks have sent to the sound (sc_audio_cues of
    /// each tick's events), whether or not a front end plays them. Inspection only: outside the game and its
    /// recording, and only a tick adds to it.
    int cues_voiced;
    /// StadiumSession.audioOutput: the menu's Sound (sc_audio_output), Headphones until chosen; a new game keeps it.
    int audio_output;
} sc_session;

/// A new session on these parameters, its first tick stepped with no input. The view starts as the picture.
void sc_session_init(sc_session *s, const sc_stadium_parameters *p);
void sc_session_free(sc_session *s);
/// A new game on new parameters, as StadiumSession.reset does: everything but the view starts again.
void sc_session_reset(sc_session *s, const sc_stadium_parameters *p);
/// StadiumSession.base: the shipped parameters with this picture and seed.
void sc_session_base(float view_w, float view_h, int64_t seed, sc_stadium_parameters *out);
/// Play again on the view's picture with a new seed, in the session's view profile.
void sc_session_play_again(sc_session *s, int64_t seed);
/// StadiumSession.viewResized: adopts a new view's picture (with a new seed) only before play starts, in the first
/// two seconds with nothing touched; later the picture stays and is scaled onto the view. Returns whether the game
/// started again.
bool sc_session_view_resized(sc_session *s, float view_w, float view_h, int64_t seed);

sc_picture_map sc_session_map(const sc_session *s);
/// The picture the ride shows now (Cameras.view).
sc_pinhole sc_session_camera(const sc_session *s);

/// The finger, in view points: one at a time, and none while the interlude has the ride.
bool sc_session_finger_began(sc_session *s, double x, double y);
void sc_session_finger_moved(sc_session *s, double x, double y);
void sc_session_finger_ended(sc_session *s, double x, double y);
/// Releases a held bubble without firing it.
void sc_session_finger_cancelled(sc_session *s);
/// StadiumSession.acceptsStroke: no finger down, no scripted stroke or assist running, no interlude.
bool sc_session_accepts_stroke(const sc_session *s);

/// VoiceOver's actions (StadiumSession.accessibleBounce, accessibleShot, accessibleWhaley). A bounce taps beside a rear
/// wheel (the left steers right), clear of the pipes and the other wheels; a shot, once the featured fan's reel has
/// settled, creates a bubble, carries it onto his head and holds it there until it locks and fires; a lift carries a
/// bubble onto the board and lifts Whaley, for ten seconds at most. Each runs only while a stroke would be accepted.
void sc_session_accessible_bounce(sc_session *s, bool left);
/// accessibleBounce's spot for a wheel (sc_wheel order) on the picture: the first of sixteen points round it, either side
/// of the direction away from the wheels' centre in turn, clear of the pipes and the other wheels; else the point straight
/// away. False when the wheel is not on the picture.
bool sc_bounce_spot(const sc_bullpen_cart_on_picture *on, int wheel, double small, double *x, double *y);
void sc_session_accessible_shot(sc_session *s);
void sc_session_accessible_whaley(sc_session *s);

/// The billboard's picture on the view, clockwise from the top left; false when it cannot be drawn.
bool sc_session_billboard(const sc_session *s, float x[4], float y[4]);
/// The middle of the bubble that somebody holds is on it. Letting go now would lead in, if the billboard leads anywhere.
/// A bubble that is on the Jumbotron, has the ball in it or is locked on a fan is meant for these.
bool sc_session_on_billboard(const sc_session *s);
/// One more action for whoever doesn't see the ride: carries a bubble onto the billboard and lets go of it. If the billboard
/// is out of the picture just then, or the bubble gets lost on the way, it leads in without one.
void sc_session_accessible_billboard(sc_session *s);

/// The menu's state as the menu shows it (StadiumSession.refreshMenu): a picked level or parking before the tick that
/// applies it.
int sc_session_repeat_state(const sc_session *s);
bool sc_session_parked(const sc_session *s);

/// FingerTouchModel (Model/FingerTouchModel.swift): the one touch the session follows. The first touch that the session
/// accepts is the finger; other touches, and touches while a stroke runs, are ignored until it lifts.
typedef struct sc_touch_model {
    bool has_touch;
    long touch;
} sc_touch_model;

void sc_touch_began(sc_touch_model *m, sc_session *s, long id, double x, double y);
void sc_touch_moved(sc_touch_model *m, sc_session *s, long id, double x, double y);
void sc_touch_ended(sc_touch_model *m, sc_session *s, long id, double x, double y);
void sc_touch_cancelled(sc_touch_model *m, sc_session *s, long id);

/// The menu's toggles, applied on the next tick: a repeat state (sc_repeat_state), parking.
void sc_session_set_repeat(sc_session *s, int state);
void sc_session_set_parked(sc_session *s, bool on);
/// The phone's Done: counts once, and only while the fan is browsing.
void sc_session_done(sc_session *s);
/// StadiumSession.phoneTouch: a touch on the phone's screen, in its points, which the fan's finger follows. It
/// enters no input: the game never sees it.
void sc_session_phone_touch(sc_session *s, int phase, double x, double y);

/// One 60 Hz tick with the queued finger and toggles.
void sc_session_advance(sc_session *s);
/// One tick with this input instead (a recording's or a scripted hand's); the queue and toggles wait.
void sc_session_advance_with(sc_session *s, const sc_input *input);

/// The session's recording (it borrows the session's inputs: do not free it).
sc_recording sc_session_recording(const sc_session *s);

#ifdef __cplusplus
}
#endif

#endif

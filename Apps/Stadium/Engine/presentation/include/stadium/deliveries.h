// The deliveries and the marks they leave (milestone 3c): StadiumKit's StadiumPresenter, its Delivery sequences and
// its ResidueBook, ported from Presentation/Presenter.swift, Deliveries.swift and Residue.swift, and the last shot's
// flight the session keeps for Whaley's gaze (Model/CannonArtwork.swift).
//
//   Delivery              one visual sequence per fired event: four waves of four hot dogs, or one bun or mustard
//   Delivery.pieces       every piece's state at a tick: waiting, travelling, resting on the recipient, in the
//                         receiving hand, falling away, cleared
//   ResidueBook           the condiment marks of each recipient's first completed hit, for the rest of the session
//   StadiumPresenter      the deliveries under way, the residue and who is catching, consumed once per step
//
// The presenter is presentation state derived from snapshots alone: consuming a tick twice changes nothing, and
// rebuilding from the start reproduces it.

#ifndef STADIUM_DELIVERIES_H
#define STADIUM_DELIVERIES_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/presentation.h"
#include "stadium/stadium.h"
#include "stadium/thought.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: DeliveryTiming

#define SC_DELIVERY_WAVES 4
#define SC_DELIVERY_PER_WAVE 4
#define SC_DELIVERY_PIECES (SC_DELIVERY_WAVES * SC_DELIVERY_PER_WAVE)
#define SC_DELIVERY_WAVE_DELAY 6
#define SC_DELIVERY_TRAVEL 30
/// The last wave arrives here; the mark set is committed on the same tick.
#define SC_DELIVERY_MARK_AGE ((SC_DELIVERY_WAVES - 1) * SC_DELIVERY_WAVE_DELAY + SC_DELIVERY_TRAVEL)
/// Loose pieces have fallen away and cleared by this age.
#define SC_DELIVERY_CLEANUP_AGE 72
#define SC_DELIVERY_SINGLE_TRAVEL 20

static inline int sc_delivery_start(int wave) { return wave * SC_DELIVERY_WAVE_DELAY; }
static inline int sc_delivery_arrival(int wave) { return sc_delivery_start(wave) + SC_DELIVERY_TRAVEL; }
/// DeliveryTiming.accumulated: the pieces resting on the recipient, the one in the grip included, at an age.
int sc_delivery_accumulated(int age);

// MARK: Delivery

/// Session generation, simulation tick and position in that tick's event list.
typedef struct sc_delivery_id {
    int generation, tick, ordinal;
} sc_delivery_id;

/// Negative, zero or positive as a comes before, with or after b.
int sc_delivery_id_compare(sc_delivery_id a, sc_delivery_id b);
static inline bool sc_delivery_id_equal(sc_delivery_id a, sc_delivery_id b) { return sc_delivery_id_compare(a, b) == 0; }

/// A delivery's wave and position, numbered independently within it.
typedef struct sc_piece_id {
    sc_delivery_id delivery;
    int wave, position;
} sc_piece_id;

static inline int sc_piece_index(const sc_piece_id *p) { return p->wave * SC_DELIVERY_PER_WAVE + p->position; }

typedef enum sc_piece_kind {
    SC_PIECE_WAITING,
    SC_PIECE_TRAVELLING,
    SC_PIECE_ATTACHED,
    SC_PIECE_HELD,
    SC_PIECE_FALLING,
    SC_PIECE_CLEARED
} sc_piece_kind;

/// PieceView: a piece and its state; `progress` is a travelling piece's path (0 at launch) or a falling one's fall,
/// `slot` an attached or falling piece's resting place.
typedef struct sc_piece_view {
    sc_piece_id id;
    int kind;
    int slot;
    float progress;
} sc_piece_view;

static inline bool sc_piece_on_recipient(int kind) { return kind == SC_PIECE_ATTACHED || kind == SC_PIECE_HELD; }

typedef struct sc_delivery {
    sc_delivery_id id;
    /// sc_item.
    int item;
    /// The figure the item actually reached, or -1 for a miss.
    int recipient;
    /// 0 for the head and 1 for the torso, as the event reports it; -1 for a miss.
    int part;
    /// The incident's figure when the item was fired, if a request was live; -1 otherwise.
    int requester;
    /// Fired by the phone interlude's departure rather than a player decision.
    bool departure;
    /// The delivery mount at the event tick, and where a miss travels out of view, in scene coordinates.
    sc_v3f from, away;
    /// Which of the first wave's pieces goes to the receiving hand.
    int grip_position;
    /// Field's barrel moves between waves. Capture the lip at each launch while retaining
    /// the original mount for the Revision 1 cart. Bit w records a sample for wave w.
    sc_v3f launch[SC_DELIVERY_WAVES];
    unsigned launched;
} sc_delivery;

static inline bool sc_delivery_hot_dogs(const sc_delivery *d) { return d->item == SC_ITEM_HOT_DOG; }
static inline bool sc_delivery_marks_recipient(const sc_delivery *d) { return d->item == SC_ITEM_HOT_DOG && d->recipient >= 0; }
static inline int sc_delivery_age(const sc_delivery *d, int tick) { return tick - d->id.tick; }
/// The last tick on which any piece can be visible, before grip ownership.
int sc_delivery_lifetime(const sc_delivery *d);
/// Delivery.pieces: every piece at a tick, in wave and position order; returns the count (16, or 1 for a single item).
int sc_delivery_pieces(const sc_delivery *d, int tick, bool holds_grip, sc_piece_view out[SC_DELIVERY_PIECES]);

/// RideRig.itemFlight: from the mount to the figure's head (part 0) or torso, or for no figure 60 m along the turret's
/// view.
void sc_ride_item_flight(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count, int figure,
                         int part, sc_v3f *from, sc_v3f *to);
/// Delivery.make: the delivery a fired event begins; false for any other event.
bool sc_delivery_make(const sc_ride_event *e, int ordinal, const sc_snapshot *s, int generation, int64_t seed, const sc_stadium_parameters *p,
                      const sc_figure *figures, int figure_count, sc_delivery *out);

// MARK: ResidueBook

/// MarkRegion, in its order (fc_mark_region's).
typedef enum sc_mark_region {
    SC_MARK_LEFT_CHEEK,
    SC_MARK_RIGHT_CHEEK,
    SC_MARK_CHEST_LEFT,
    SC_MARK_CHEST_RIGHT,
    SC_MARK_BELLY,
    SC_MARK_LEFT_SHOULDER,
    SC_MARK_RIGHT_SHOULDER,
    SC_MARK_LEFT_SLEEVE,
    SC_MARK_RIGHT_SLEEVE,
    SC_MARK_LAP_LEFT,
    SC_MARK_LAP_RIGHT,
    SC_MARK_REGIONS
} sc_mark_region;

extern const char *const sc_mark_region_names[SC_MARK_REGIONS];
/// Outside the eyes and mouth, so the expression stays readable.
static inline bool sc_mark_on_face(int region) { return region == SC_MARK_LEFT_CHEEK || region == SC_MARK_RIGHT_CHEEK; }

typedef enum sc_condiment { SC_CONDIMENT_KETCHUP, SC_CONDIMENT_MUSTARD } sc_condiment;

/// One mark: a region, a position inside it in -1...1, a size in metres and a rotation; a streak is elongated, a dab
/// round.
typedef struct sc_mark {
    int region, condiment;
    float u, v, size, angle;
    bool streak;
} sc_mark;

bool sc_mark_equal(const sc_mark *a, const sc_mark *b);

/// The first completed set persists without refresh (chapter 27, DD-R3-5): later hits count but add no marks.
#define SC_RESIDUE_SETS_PER_FIGURE 1
#define SC_RESIDUE_MARKS_PER_SET 4
#define SC_RESIDUE_MAX_MARKS (SC_RESIDUE_SETS_PER_FIGURE * SC_RESIDUE_MARKS_PER_SET)

typedef struct sc_residue_book {
    int figure_count;
    /// Per figure: whether its set is committed, the delivery it came from and its marks, and the hits counted.
    bool *has_set;
    sc_delivery_id *set_delivery;
    sc_mark (*marks)[SC_RESIDUE_MARKS_PER_SET];
    int *hits;
    /// Every delivery committed, so none counts twice.
    int committed_count, committed_capacity;
    sc_delivery_id *committed;
} sc_residue_book;

/// ResidueBook.layout: a face mark, two clothing marks and one lap or sleeve mark, from the stable variation function.
void sc_residue_layout(int64_t seed, int figure, int hit, sc_delivery_id delivery, sc_mark out[SC_RESIDUE_MARKS_PER_SET]);
/// The figure's marks; returns the count (0 or SC_RESIDUE_MARKS_PER_SET).
int sc_residue_marks(const sc_residue_book *b, int figure, sc_mark out[SC_RESIDUE_MAX_MARKS]);
static inline int sc_residue_hits(const sc_residue_book *b, int figure) {
    return figure >= 0 && figure < b->figure_count ? b->hits[figure] : 0;
}
/// ResidueBook.commit: the set of a valid hot-dog recipient's first completed hit; later hits count and add none.
void sc_residue_commit(sc_residue_book *b, const sc_delivery *d, int64_t seed);
bool sc_residue_equal(const sc_residue_book *a, const sc_residue_book *b);

// MARK: MarkStyle

/// MarkStyle (Figures/PortraitDrawing.swift): how a package draws the committed marks, from its effect.residue recipe.
typedef struct sc_mark_style {
    /// sc_skin_style: rounded (soft-edged dabs and streaks) or stacked (flat rectangles).
    int style;
    sc_paint ketchup, mustard;
    /// Field r2 (chapter 18): each hit leaves one red streak and a pair of yellow drops across the cheek and shirt.
    bool streak_and_drops;
} sc_mark_style;

/// PortraitContext.markStyle with no recipe.
sc_mark_style sc_mark_style_default(void);
static inline sc_paint sc_mark_paint(const sc_mark_style *s, int condiment) { return condiment == SC_CONDIMENT_KETCHUP ? s->ketchup : s->mustard; }
/// MarkStyle.arranged: the marks as drawn; the streak-and-drops style turns each set into a streak on one of its first
/// two surfaces and a pair of drops on the other. Returns the count written (at most cap).
int sc_mark_arranged(const sc_mark_style *s, const sc_mark *marks, int count, sc_mark *out, int cap);
#define SC_MARK_OUTLINE 14
/// MarkStyle.outline: the mark's outline in its own plane, metres; returns the point count.
int sc_mark_outline(const sc_mark_style *s, const sc_mark *m, sc_v2f out[SC_MARK_OUTLINE]);

// MARK: StadiumPresenter

/// Concurrent deliveries kept at once; finished ones leave first.
#define SC_PRESENTER_DELIVERIES 6

typedef struct sc_presenter {
    int generation;
    int64_t seed;
    /// The last tick consumed; -1 before the first.
    int tick;
    int delivery_count, delivery_capacity;
    sc_delivery *deliveries;
    sc_residue_book residue;
    /// Interactive figures in the core's catch pose at the current tick.
    int figure_count;
    bool *catching;
    /// The turf's wear from the start of the game (milestone 4b); a new game starts again on the seeded surface.
    sc_turf_wear wear;
    sc_wheel_track wheels;
} sc_presenter;

void sc_presenter_init(sc_presenter *pr, int generation, int64_t seed, int figure_count);
void sc_presenter_free(sc_presenter *pr);
/// A deep copy, for a rebuild to compare with.
void sc_presenter_copy(sc_presenter *out, const sc_presenter *from);
bool sc_presenter_equal(const sc_presenter *a, const sc_presenter *b);
/// StadiumPresenter.consume: once per new tick; an older or repeated tick changes nothing.
void sc_presenter_consume(sc_presenter *pr, const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count);
/// The newest arrived delivery to a person in the catch pose owns the receiving hand.
bool sc_presenter_holds_grip(const sc_presenter *pr, const sc_delivery *d);
bool sc_presenter_finished(const sc_presenter *pr, const sc_delivery *d);
/// A delivery's pieces at the presenter's tick, the grip as it is owned.
int sc_presenter_pieces(const sc_presenter *pr, const sc_delivery *d, sc_piece_view out[SC_DELIVERY_PIECES]);
/// StadiumPresenter.rebuild: every snapshot up to a tick folded into a new presenter.
void sc_presenter_rebuild(sc_presenter *out, const sc_snapshot *snapshots, int count, int through, int generation, int64_t seed,
                          const sc_stadium_parameters *p, const sc_figure *figures, int figure_count);

// MARK: The last flight

/// CannonArtwork.Flight: the last fired shot, kept for Whaley's gaze.
typedef struct sc_flight {
    bool has;
    int tick;
    sc_v3f from, to;
    int item;
} sc_flight;

/// CannonArtwork.durationTicks: a hot-dog shot's last arrival.
#define SC_CANNON_DURATION (SC_DELIVERY_TRAVEL + (SC_DELIVERY_WAVES - 1) * SC_DELIVERY_WAVE_DELAY)
/// CannonArtwork.activeAge: the shot's age while it owns the gaze (until its last arrival), or -1.
int sc_flight_active_age(const sc_flight *f, int tick);
/// Ticks since this wave left the barrel, or -1 between volleys. A bun or mustard has one impulse.
int sc_cannon_pulse_age(const sc_flight *flight, int tick);

#ifdef __cplusplus
}
#endif

#endif

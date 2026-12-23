// The cart assembly as StadiumScene places it (milestone 3a): every piece a front end draws for the Bullpen Cart and
// its occupants, with the frame it goes in, from a snapshot alone (StadiumEntities.mirror, mirrorFitting and
// MascotModel.apply in StadiumKit/Views/StadiumScene.swift). The pieces' meshes are the baked files: the package's
// cart-body, cart-detail, cart-wheel, cart-turret, cart-barrel, cart-turntable and cart-strut-* (in their own frames),
// and the mascots' flame.glb and whaley.glb (in the occupant's frame).

#ifndef STADIUM_RIDE_SCENE_H
#define STADIUM_RIDE_SCENE_H

#include <stdbool.h>

#include "stadium/deliveries.h"
#include "stadium/mascots.h"
#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum sc_cart_piece {
    SC_PIECE_BODY = 0,
    SC_PIECE_DETAIL,
    SC_PIECE_WHEEL,
    SC_PIECE_TURRET,
    SC_PIECE_BARREL,
    SC_PIECE_TURNTABLE,
    SC_PIECE_STRUT_LOWER,
    SC_PIECE_STRUT_MIDDLE,
    SC_PIECE_STRUT_UPPER,
    SC_PIECE_FLAME,
    /// Whaley's body, face and cap; then the parts that move on it.
    SC_PIECE_WHALEY,
    SC_PIECE_WHALEY_FIN_LEFT,
    SC_PIECE_WHALEY_FIN_RIGHT,
    SC_PIECE_WHALEY_TAIL,
    SC_PIECE_WHALEY_EYES_LEFT,
    SC_PIECE_WHALEY_EYES_RIGHT,
    SC_CART_PIECES
} sc_cart_piece;

/// The pieces' names, as the files and the nodes of whaley.glb call them.
extern const char *const sc_cart_piece_names[SC_CART_PIECES];

/// The cart as the package draws it.
typedef struct sc_cart_look {
    /// Field r2's constructed ride: the library's wheel (the left ones turned outward), its fitting and fine paint.
    /// Otherwise the Revision 1 cart, whose wheel file already lies along its axle.
    bool constructed;
    /// The fine paint shows (the cart's detail switch, decided from its projected size).
    bool detail;
    /// The service fitting's measurements (cart-turntable.glb's extras.fitting); unused unless constructed.
    fc_fitting fitting;
    /// Keep the initial pose throughout each impulse while preserving aim and launch positions.
    bool reduced_motion;
} sc_cart_look;

typedef struct sc_cart_placement {
    int piece;
    /// The wheel's index, in the core's order, for SC_PIECE_WHEEL.
    int wheel;
    /// Where the piece's points go: for the cart's files from their own frames, for the mascots' from the occupant's.
    sc_frame frame;
} sc_cart_placement;

#define SC_CART_PLACEMENTS 20

/// Whaley's place in the dish's cradle, which keeps the logical place with the dish.
sc_v3f sc_cart_whaley_origin(const sc_snapshot *s, const sc_stadium_parameters *p);
/// The spray as drawn (RideRig.sprayShown): hidden while the board or the phone has the picture, and while a shot is
/// in flight (firing); NULL for none.
const sc_water_spray *sc_ride_spray_shown(const sc_snapshot *s, bool firing);

/// Every piece of the cart assembly, in drawing order, for this snapshot, the wheels' roll and the last shot's flight
/// (NULL for none); returns the count. The whole assembly fades together (sc_ride_cart_opacity).
int sc_cart_scene(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_cart_look *look, const float roll[4], const sc_figure *figures,
                  int figure_count, const sc_flight *flight, sc_cart_placement out[SC_CART_PLACEMENTS]);

/// The barrel's pivot in the turret's frame.
extern const sc_v3f sc_cart_barrel_pivot;

/// The lip of the Field barrel in world coordinates. Its firing axis is -barrel->z.
sc_v3f sc_cart_barrel_tip(const sc_frame *barrel);

#ifdef __cplusplus
}
#endif

#endif

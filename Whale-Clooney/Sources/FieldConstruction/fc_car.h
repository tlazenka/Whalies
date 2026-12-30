// Measurements shared by the rounded and faceted ride cars.
#ifndef FC_CAR_H
#define FC_CAR_H

#include "fc_internal.h"

typedef struct {
    const fc_params *p;
    float front, back, side, radius, hub, origin;  // rig, metres; hub and origin are heights above the ground
    float u;                                        // drawing unit: wheelbase / 100
    float travel;                                   // largest rise of a tyre against the shell, metres
    float margin;                                   // clearance kept around every moving surface
    float archA;                                    // half-width of each arch opening
    float lip;                                      // arch lip band
    float well;                                     // inner wall of the wheel wells (top)
    float wellFloor;                                // the centre body's floor half-width
    float cabinFloor;                               // floor inside the open cabin
    float floorY, waist, crown, deck, cowl, nose, noseZ, tailZ, recessZ, cabinFront, cabinBack;
    float pipeSide, pipeHeight, pipeBack;
    float driverX, driverZ, driverY, driverR;
    int fieldFinish;                                // Field livery and fittings for the raylib bake
    int splash;                                     // paint layer on (Field r2) or plain (fit studies)
} car;

/// Height above the ground to car-local y.
static float G(const car *c, float h) { return h - c->origin; }

void fc_faceted_body(fc_mesh *mesh, const car *c, int detail);
void fc_faceted_wheel(fc_mesh *mesh, float radius, float half_width);
void fc_faceted_mount(fc_mesh *mesh, const fc_params *params, int part);

#endif

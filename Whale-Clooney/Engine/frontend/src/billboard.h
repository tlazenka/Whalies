// The billboard in the front end (billboard.c). It is drawn with the commands of the Field models, and the other packages have
// the same one.
#ifndef STADIUM_FRONTEND_BILLBOARD_H
#define STADIUM_FRONTEND_BILLBOARD_H

#include "saturn.h"

/// Its commands: the picture, four sides of a frame, the lamps and two posts
#define FE_BILLBOARD_COMMANDS 8

typedef struct fe_billboard {
    Texture2D picture;
    /// The same with ten times as many dots across. Only the way to whoever has let go there needs it, and loads it.
    Texture2D closer;
    char dir[1024];
} fe_billboard;

/// Both pictures are in this folder. Records/billboard.py makes them.
void fe_billboard_load(fe_billboard *b, const char *dir);
void fe_billboard_unload(fe_billboard *b);
/// Of the one in the scene
int fe_billboard_texels(const fe_billboard *b);
/// In the scene, with a green edge while somebody holds a bubble over it. Culling is off.
void fe_billboard_draw(const fe_billboard *b, fe_saturn *r, const sc_session *s);
/// Above the scene, and under the bubbles: the green around it.
void fe_billboard_glow(const sc_session *s, const sc_frontend_options *o);
/// While somebody holds a bubble over it: what happens if that is let go, and whose the portraits are (overlays.c)
void fe_billboard_caption(const sc_session *s, const sc_frontend_options *o);

/// The front end's (frontend.c)
fe_billboard *fe_frontend_billboard(sc_frontend *f);

#endif

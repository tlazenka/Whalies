// The cast and the seat plan (stadium/cast.h): StadiumKit's Variation (Presentation/Variation.swift),
// ResolvedSkin.variant (Skin/SkinValidator.swift), CrowdCast (Presentation/CrowdCast.swift) and VenueLayout
// (Presentation/VenueLayout.swift), ported line by line, Float where the Swift uses Float and Double where it uses
// Double, in its order of operations.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/cast.h"
#include "stadium/glb.h"

// MARK: A package's people

const char *const sc_cast_role_names[SC_CAST_ROLES] = {"spectator.child", "spectator.teen", "spectator.adult", "spectator.olderAdult",
                                                       "field.pitcher",   "field.catcher",  "field.batter",    "field.official",
                                                       "field.infielder", "field.outfielder", "field.runner"};

int sc_cast_role_named(const char *name) {
    for (int r = 0; name && r < SC_CAST_ROLES; r++) {
        if (strcmp(name, sc_cast_role_names[r]) == 0) {
            return r;
        }
    }
    return -1;
}

float sc_cast_standing_height(const fc_figure_build *b) { return (b->foot + b->shin + b->thigh + b->torso + b->neck + 1) * b->head; }

/// FieldGeometry.adultHeight: the first adult variant named adult-cap, else the first adult; 1.832 with none.
static float adult_height(const sc_cast_package *p) {
    int n = p->count[SC_ROLE_ADULT];
    for (int i = 0; i < n; i++) {
        if (strstr(p->people[SC_ROLE_ADULT][i].variant, "adult-cap")) {
            return sc_cast_standing_height(&p->people[SC_ROLE_ADULT][i].build);
        }
    }
    return n > 0 ? sc_cast_standing_height(&p->people[SC_ROLE_ADULT][0].build) : SC_CAST_ADULT_HEIGHT;
}

static bool failf(char *error, size_t size, const char *what, const char *detail) {
    if (error && size) {
        snprintf(error, size, "%s%s%s", what, detail ? ": " : "", detail ? detail : "");
    }
    return false;
}

static unsigned char *read_whole(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = malloc(n > 0 ? (size_t)n : 1);
    *size = n > 0 ? fread(data, 1, (size_t)n, f) : 0;
    fclose(f);
    return data;
}

/// The looks with no recipe: PortraitContext's defaults.
static void default_looks(sc_cast_package *out) {
    out->marks = sc_mark_style_default();
    out->thought.fill = sc_thought_paper;
    out->thought.ink = sc_thought_ink;
    out->thought_style = SC_STYLE_ROUNDED;
}

/// Three numbers in 0...1 as a paint (SkinRecipe.paint), else the fallback.
static sc_paint json_paint(const sc_json *a, sc_paint fallback) {
    bool ok = a && a->type == SC_JSON_ARRAY && a->count == 3;
    for (int c = 0; ok && c < 3; c++) {
        const sc_json *v = a->items[c];
        ok = v->type == SC_JSON_NUMBER && isfinite(v->number) && v->number >= 0 && v->number <= 1;
    }
    return ok ? sc_paint_make(a->items[0]->number, a->items[1]->number, a->items[2]->number) : fallback;
}

static int json_style(const sc_json *v) {
    return v && v->type == SC_JSON_STRING && strcmp(v->string, "stacked") == 0 ? SC_STYLE_STACKED : SC_STYLE_ROUNDED;
}

/// The cast's looks as assets.json records them (DD-ENG-35); false when they are missing.
static bool looks_from_json(const sc_json *cast, sc_cast_package *out) {
    const sc_json *marks = sc_json_get(cast, "marks"), *thought = sc_json_get(cast, "thought");
    if (!marks || !thought) {
        return false;
    }
    default_looks(out);
    out->marks.ketchup = json_paint(sc_json_get(marks, "ketchup"), out->marks.ketchup);
    out->marks.mustard = json_paint(sc_json_get(marks, "mustard"), out->marks.mustard);
    const sc_json *drops = sc_json_get(marks, "streakAndDrops");
    out->marks.streak_and_drops = drops && drops->type == SC_JSON_BOOL && drops->boolean;
    out->marks.style = json_style(sc_json_get(marks, "style"));
    out->thought.fill = json_paint(sc_json_get(thought, "fill"), out->thought.fill);
    out->thought.ink = json_paint(sc_json_get(thought, "ink"), out->thought.ink);
    out->thought_style = json_style(sc_json_get(thought, "style"));
    return true;
}

/// The same from the package's effect.residue and signal.thought recipes (PortraitContext.markStyle, .thoughtPalette).
static void looks_from_package(const sc_package *p, sc_cast_package *out) {
    default_looks(out);
    const sc_json *residue = sc_package_recipe(p, "effect.residue", NULL), *thought = sc_package_recipe(p, "signal.thought", NULL);
    const sc_json *residue_colours = residue ? sc_json_get(sc_json_get(residue, "parameters"), "colors") : NULL;
    const sc_json *thought_colours = thought ? sc_json_get(sc_json_get(thought, "parameters"), "colors") : NULL;
    out->marks.ketchup = json_paint(sc_json_get(residue_colours, "ketchup"), out->marks.ketchup);
    out->marks.mustard = json_paint(sc_json_get(residue_colours, "mustard"), out->marks.mustard);
    const sc_json *pattern = residue ? sc_json_get(sc_json_get(residue, "parameters"), "pattern") : NULL;
    out->marks.streak_and_drops = pattern && pattern->type == SC_JSON_STRING && strcmp(pattern->string, "streak and drops") == 0;
    out->marks.style = json_style(residue ? sc_json_get(residue, "style") : NULL);
    out->thought.fill = json_paint(sc_json_get(thought_colours, "fill"), out->thought.fill);
    out->thought.ink = json_paint(sc_json_get(thought_colours, "ink"), out->thought.ink);
    out->thought_style = json_style(thought ? sc_json_get(thought, "style") : NULL);
}

// MARK: The board's looks

const sc_support_look sc_support_look_field = {SC_STYLE_ROUNDED, {0.32, 0.36, 0.42}, {0.2, 0.42, 0.62}, {0.1, 0.1, 0.11}};

const int sc_board_prop_library[SC_BOARD_PROPS] = {FC_PROP_HOT_DOG, FC_PROP_BUN,  FC_PROP_MUSTARD, FC_PROP_PHONE, FC_PROP_COLLECTIBLE_BODY,
                                                   FC_PROP_COLLECTIBLE_HEAD, FC_PROP_BALL, FC_PROP_GLOVE,   FC_PROP_BAT};
const char *const sc_board_prop_names[SC_BOARD_PROPS] = {"hotDog", "bun", "mustard", "phone", "collectibleBody", "collectibleHead",
                                                         "ball",   "glove", "bat"};

/// FieldGeometry.propColours: the recipes a prop takes its colours from by slot name, its own role, the food's, then
/// the home club's.
static const char *const board_prop_roles[SC_BOARD_PROPS] = {"prop.hotDog", "prop.bun",  "prop.mustard", "prop.phone", "prop.collectible",
                                                             "prop.collectible", "prop.ball", "prop.glove",  "prop.bat"};

sc_board_looks sc_board_looks_default(void) {
    sc_board_looks l;
    memset(&l, 0, sizeof l);
    l.outline = 1;
    l.seat = l.wheelchair = sc_support_look_field;
    // PortraitContext.items' defaults, Look.phone and the phone's screen, CollectibleArt.art's, and with no package the
    // result marks' Color.green and Color.red (SwiftUI's light system green and red).
    l.item_style = SC_STYLE_ROUNDED;
    l.bun = sc_paint_make(0.92, 0.67, 0.34), l.filling = sc_paint_make(0.72, 0.22, 0.13), l.stripe = sc_paint_make(1, 0.84, 0.1);
    l.phone_back = sc_paint_make(0.1, 0.1, 0.12), l.phone_screen = sc_paint_make(0.3, 0.55, 0.85);
    l.collectible_style = SC_STYLE_ROUNDED;
    l.collectible_body = sc_paint_make(0.2, 0.45, 0.75), l.collectible_head = sc_paint_make(0.96, 0.9, 0.82);
    l.collectible_cap = sc_paint_make(0.85, 0.2, 0.2), l.collectible_lit = sc_paint_make(1, 0.231, 0.188);
    l.correct = sc_paint_make(0.204, 0.78, 0.349), l.incorrect = sc_paint_make(1, 0.231, 0.188);
    // Look.white for the ball, FieldCast.equipment's wood and leather, RideRig.wearPieces' worn turf; no badge.
    l.ball = sc_paint_make(1, 1, 1), l.bat_wood = sc_paint_make(0.82, 0.66, 0.42), l.glove_leather = sc_paint_make(0.55, 0.32, 0.16);
    l.worn = sc_paint_make(0.45, 0.4, 0.22);
    return l;
}

static bool support_equal(const sc_support_look *a, const sc_support_look *b) {
    return a->style == b->style && sc_paint_equal(a->frame, b->frame) && sc_paint_equal(a->cushion, b->cushion) && sc_paint_equal(a->tyre, b->tyre);
}

bool sc_board_looks_equal(const sc_board_looks *a, const sc_board_looks *b) {
    bool same = a->outline == b->outline && support_equal(&a->seat, &b->seat) && support_equal(&a->wheelchair, &b->wheelchair) &&
                a->item_style == b->item_style && sc_paint_equal(a->bun, b->bun) && sc_paint_equal(a->filling, b->filling) &&
                sc_paint_equal(a->stripe, b->stripe) && sc_paint_equal(a->phone_back, b->phone_back) &&
                sc_paint_equal(a->phone_screen, b->phone_screen) && a->collectible_style == b->collectible_style &&
                sc_paint_equal(a->collectible_body, b->collectible_body) && sc_paint_equal(a->collectible_head, b->collectible_head) &&
                sc_paint_equal(a->collectible_cap, b->collectible_cap) && sc_paint_equal(a->collectible_lit, b->collectible_lit) &&
                sc_paint_equal(a->correct, b->correct) && sc_paint_equal(a->incorrect, b->incorrect) && sc_paint_equal(a->ball, b->ball) &&
                sc_paint_equal(a->bat_wood, b->bat_wood) && sc_paint_equal(a->glove_leather, b->glove_leather) &&
                sc_paint_equal(a->worn, b->worn) && a->badge.shown == b->badge.shown;
    if (same && a->badge.shown) {
        same = strcmp(a->badge.short_name, b->badge.short_name) == 0 && sc_paint_equal(a->badge.primary, b->badge.primary) &&
               sc_paint_equal(a->badge.secondary, b->badge.secondary) && a->badge.folded_tab == b->badge.folded_tab;
    }
    // The same paint for each slot, in any order (assets.json keeps its keys sorted).
    for (int p = 0; same && p < SC_BOARD_PROPS; p++) {
        same = a->props[p].count == b->props[p].count;
        for (int i = 0; same && i < a->props[p].count; i++) {
            bool found = false;
            for (int k = 0; k < b->props[p].count && !found; k++) {
                found = a->props[p].slots[i] == b->props[p].slots[k] && sc_paint_equal(a->props[p].paints[i], b->props[p].paints[k]);
            }
            same = found;
        }
    }
    return same;
}

sc_paint sc_prop_paint(const sc_board_looks *l, int board_prop, int slot) {
    if (board_prop >= 0 && board_prop < SC_BOARD_PROPS) {
        const sc_prop_paints *p = &l->props[board_prop];
        for (int i = 0; i < p->count; i++) {
            if (p->slots[i] == slot) {
                return p->paints[i];
            }
        }
    }
    float rgb[3];
    fc_slot_default_color(slot, rgb);
    return sc_paint_make(rgb[0], rgb[1], rgb[2]);
}

int sc_board_prop_parts(int board_prop, bool lit, fc_part *out, int cap) { return sc_board_prop_parts_at(board_prop, 0, 0, lit, out, cap); }

int sc_board_prop_parts_at(int board_prop, double unit, int detail, bool lit, fc_part *out, int cap) {
    // FieldGeometry.propParts' inputs: a unit if given (else the library's own), the detail and the close-ups'
    // tessellation.
    fc_params *q = fc_params_create();
    if (unit > 0) {
        fc_params_set(q, "prop.unit", unit);
    }
    fc_params_set(q, "prop.detail", detail);
    fc_params_set(q, "prop.fieldFinish", 1);
    fc_params_set(q, "collectible.lit", lit ? 1 : 0);
    fc_params_set(q, "prop.rings", 8);
    fc_params_set(q, "prop.segments", 14);
    int n = fc_prop_parts(sc_board_prop_library[board_prop], q, out, cap);
    fc_params_destroy(q);
    return n;
}

static int slot_named(const char *name) {
    for (int s = 0; s < fc_slot_count(); s++) {
        if (strcmp(fc_slot_name(s), name) == 0) {
            return s;
        }
    }
    return -1;
}

static sc_support_look json_support(const sc_json *o) {
    sc_support_look l = sc_support_look_field;
    l.style = json_style(sc_json_get(o, "style"));
    l.frame = json_paint(sc_json_get(o, "frame"), l.frame);
    l.cushion = json_paint(sc_json_get(o, "cushion"), l.cushion);
    l.tyre = json_paint(sc_json_get(o, "tyre"), l.tyre);
    return l;
}

/// The board's looks as assets.json records them (DD-ENG-41); false when they are missing, or when constructed props
/// come without their paints.
static bool board_from_json(const sc_json *board, bool constructed_props, sc_board_looks *out) {
    *out = sc_board_looks_default();
    const sc_json *outline = sc_json_get(board, "outline"), *items = sc_json_get(board, "items"), *phone = sc_json_get(board, "phone");
    const sc_json *collectible = sc_json_get(board, "collectible"), *results = sc_json_get(board, "results");
    const sc_json *seat = sc_json_get(board, "seat"), *wheelchair = sc_json_get(board, "wheelchair"), *props = sc_json_get(board, "props");
    if (!outline || outline->type != SC_JSON_NUMBER || !items || !phone || !collectible || !results || !seat || !wheelchair) {
        return false;
    }
    out->outline = (float)outline->number;
    out->seat = json_support(seat);
    out->wheelchair = json_support(wheelchair);
    out->item_style = json_style(sc_json_get(items, "style"));
    out->bun = json_paint(sc_json_get(items, "bun"), out->bun);
    out->filling = json_paint(sc_json_get(items, "filling"), out->filling);
    out->stripe = json_paint(sc_json_get(items, "stripe"), out->stripe);
    out->phone_back = json_paint(sc_json_get(phone, "back"), out->phone_back);
    out->phone_screen = json_paint(sc_json_get(phone, "screen"), out->phone_screen);
    out->collectible_style = json_style(sc_json_get(collectible, "style"));
    out->collectible_body = json_paint(sc_json_get(collectible, "body"), out->collectible_body);
    out->collectible_head = json_paint(sc_json_get(collectible, "head"), out->collectible_head);
    out->collectible_cap = json_paint(sc_json_get(collectible, "cap"), out->collectible_cap);
    out->collectible_lit = json_paint(sc_json_get(collectible, "lit"), out->collectible_lit);
    out->correct = json_paint(sc_json_get(results, "correct"), out->correct);
    out->incorrect = json_paint(sc_json_get(results, "incorrect"), out->incorrect);
    // Field coverage's paints (milestone 5a), and the home badge where the package names one.
    const sc_json *field = sc_json_get(board, "field"), *badge = sc_json_get(board, "badge");
    if (!field || field->type != SC_JSON_OBJECT) {
        return false;
    }
    out->ball = json_paint(sc_json_get(field, "ball"), out->ball);
    out->bat_wood = json_paint(sc_json_get(field, "batWood"), out->bat_wood);
    out->glove_leather = json_paint(sc_json_get(field, "gloveLeather"), out->glove_leather);
    out->worn = json_paint(sc_json_get(field, "worn"), out->worn);
    if (badge) {
        const sc_json *name = sc_json_get(badge, "short"), *tab = sc_json_get(badge, "foldedTab");
        if (badge->type != SC_JSON_OBJECT || !name || name->type != SC_JSON_STRING || !name->string[0] ||
            strlen(name->string) >= sizeof out->badge.short_name || !tab || tab->type != SC_JSON_BOOL) {
            return false;
        }
        out->badge.shown = true;
        snprintf(out->badge.short_name, sizeof out->badge.short_name, "%s", name->string);
        out->badge.primary = json_paint(sc_json_get(badge, "primary"), sc_paint_make(1, 1, 1));
        out->badge.secondary = json_paint(sc_json_get(badge, "secondary"), sc_paint_make(0, 0, 0));
        out->badge.folded_tab = tab->boolean;
    }
    if (!constructed_props) {
        return true;
    }
    for (int p = 0; p < SC_BOARD_PROPS; p++) {
        const sc_json *slots = sc_json_get(props, sc_board_prop_names[p]);
        if (!slots || slots->type != SC_JSON_OBJECT || slots->count > SC_PROP_SLOTS) {
            return false;
        }
        sc_prop_paints *to = &out->props[p];
        for (int i = 0; i < slots->count; i++) {
            int slot = slot_named(slots->keys[i]);
            if (slot < 0) {
                return false;
            }
            to->slots[to->count] = slot;
            to->paints[to->count] = json_paint(slots->items[i], sc_prop_paint(out, -1, slot));
            to->count++;
        }
    }
    return true;
}

static const sc_json *recipe_colours(const sc_package *p, const char *role) {
    const sc_json *r = sc_package_recipe(p, role, NULL);
    return r ? sc_json_get(sc_json_get(r, "parameters"), "colors") : NULL;
}

static sc_support_look package_support(const sc_package *p, const char *role) {
    const sc_json *r = sc_package_recipe(p, role, NULL);
    // PortraitContext.supportLook: SupportLook.field without a recipe.
    if (!r) {
        return sc_support_look_field;
    }
    const sc_json *colours = recipe_colours(p, role);
    sc_support_look l = sc_support_look_field;
    l.style = json_style(sc_json_get(r, "style"));
    l.frame = json_paint(sc_json_get(colours, "frame"), l.frame);
    l.cushion = json_paint(sc_json_get(colours, "cushion"), l.cushion);
    l.tyre = json_paint(sc_json_get(colours, "tyre"), l.tyre);
    return l;
}

/// The board's looks from a package's recipes: PortraitContext.outline, .supportLook, .items; StadiumScene's phone;
/// CollectibleArt.art; the result strip's marks; FieldGeometry.propColours for each constructed prop's slots.
float sc_portrait_outline(const sc_json *number) {
    // number("outline", 1), bounded so a package cannot hide the drawing.
    float weight = number && number->type == SC_JSON_NUMBER && isfinite(number->number) ? (float)number->number : 1;
    return fminf(3, fmaxf(0.5f, weight));
}

void sc_board_looks_load(const sc_package *p, bool constructed_props, sc_board_looks *out) {
    *out = sc_board_looks_default();
    const sc_json *portrait = sc_package_recipe(p, "display.portrait", NULL);
    out->outline = sc_portrait_outline(portrait ? sc_json_get(sc_json_get(portrait, "parameters"), "outline") : NULL);
    out->seat = package_support(p, "support.seat");
    out->wheelchair = package_support(p, "support.wheelchair");
    const sc_json *food = sc_package_recipe(p, "prop.hotDog", NULL), *food_colours = recipe_colours(p, "prop.hotDog");
    out->item_style = json_style(food ? sc_json_get(food, "style") : NULL);
    out->bun = json_paint(sc_json_get(food_colours, "bun"), out->bun);
    out->filling = json_paint(sc_json_get(food_colours, "filling"), out->filling);
    out->stripe = json_paint(sc_json_get(food_colours, "stripe"), out->stripe);
    const sc_json *phone = recipe_colours(p, "prop.phone");
    out->phone_back = json_paint(sc_json_get(phone, "back"), out->phone_back);
    out->phone_screen = json_paint(sc_json_get(phone, "screen"), out->phone_screen);
    const sc_json *collectible = sc_package_recipe(p, "prop.collectible", NULL), *doll = recipe_colours(p, "prop.collectible");
    out->collectible_style = json_style(collectible ? sc_json_get(collectible, "style") : NULL);
    out->collectible_body = json_paint(sc_json_get(doll, "body"), out->collectible_body);
    out->collectible_head = json_paint(sc_json_get(doll, "head"), out->collectible_head);
    out->collectible_cap = json_paint(sc_json_get(doll, "cap"), out->collectible_cap);
    out->collectible_lit = json_paint(sc_json_get(doll, "lit"), out->collectible_lit);
    // ResultStrip: a package's mark colour, Paint(0.2, 0.7, 0.3) or Paint(0.86, 0.2, 0.18) where its recipe has none, and
    // the system colours without the recipe.
    if (sc_package_recipe(p, "signal.correct", NULL)) {
        out->correct = json_paint(sc_json_get(recipe_colours(p, "signal.correct"), "mark"), sc_paint_make(0.2, 0.7, 0.3));
    }
    if (sc_package_recipe(p, "signal.incorrect", NULL)) {
        out->incorrect = json_paint(sc_json_get(recipe_colours(p, "signal.incorrect"), "mark"), sc_paint_make(0.86, 0.2, 0.18));
    }
    // PortraitContext.ballPaint, FieldCast.equipment's colours where the props are not constructed, and
    // RideRig.wearPieces' worn turf.
    out->ball = json_paint(sc_json_get(recipe_colours(p, "prop.ball"), "leather"), out->ball);
    out->bat_wood = json_paint(sc_json_get(recipe_colours(p, "prop.bat"), "wood"), out->bat_wood);
    out->glove_leather = json_paint(sc_json_get(recipe_colours(p, "prop.glove"), "leather"), out->glove_leather);
    out->worn = json_paint(sc_json_get(recipe_colours(p, "effect.wear"), "worn"), out->worn);
    // RideRig.BoardBadge: team.home's short name (none when empty), primary and secondary, and the folded tab.
    const sc_json *home = sc_package_recipe(p, "team.home", NULL), *home_parameters = home ? sc_json_get(home, "parameters") : NULL;
    const sc_json *pattern = sc_json_get(home_parameters, "pattern");
    const char *short_name = sc_package_home_badge(p);
    if (short_name && short_name[0] && strlen(short_name) < sizeof out->badge.short_name) {
        out->badge.shown = true;
        snprintf(out->badge.short_name, sizeof out->badge.short_name, "%s", short_name);
        const sc_json *colours = recipe_colours(p, "team.home");
        out->badge.primary = json_paint(sc_json_get(colours, "primary"), sc_paint_make(1, 1, 1));
        out->badge.secondary = json_paint(sc_json_get(colours, "secondary"), sc_paint_make(0, 0, 0));
        out->badge.folded_tab = pattern && pattern->type == SC_JSON_STRING && strcmp(pattern->string, "folded tab") == 0;
    }
    if (!constructed_props) {
        return;
    }
    for (int b = 0; b < SC_BOARD_PROPS; b++) {
        const sc_json *colours[3] = {recipe_colours(p, board_prop_roles[b]), recipe_colours(p, "prop.hotDog"), recipe_colours(p, "team.home")};
        sc_prop_paints *to = &out->props[b];
        // Every slot the prop's parts use, lit (the collectible's rim) or not, in order of first use.
        for (int lit = 0; lit < 2; lit++) {
            fc_part parts[96];
            int n = sc_board_prop_parts(b, lit, parts, 96);
            for (int i = 0; i < n && i < 96; i++) {
                bool seen = false;
                for (int k = 0; k < to->count; k++) {
                    seen = seen || to->slots[k] == parts[i].slot;
                }
                if (seen || to->count >= SC_PROP_SLOTS) {
                    continue;
                }
                sc_paint paint = sc_prop_paint(out, -1, parts[i].slot);
                for (int r = 0; r < 3; r++) {
                    const sc_json *named = sc_json_get(colours[r], fc_slot_name(parts[i].slot));
                    sc_paint none = sc_paint_make(-1, -1, -1), found = json_paint(named, none);
                    if (!sc_paint_equal(found, none)) {
                        paint = found;
                        break;
                    }
                }
                to->slots[to->count] = parts[i].slot;
                to->paints[to->count] = paint;
                to->count++;
            }
        }
    }
}

/// A baked person's colours, which its materials carry as authored (extras.paint and extras.srgb, the glTF profile's
/// person materials): every paint but the sole, which a stacked figure has none of and the library derives from the
/// shoes as the package's reader does.
static bool person_colours(const sc_json *gltf, sc_person *out) {
    const sc_json *materials = sc_json_get(gltf, "materials");
    bool seen[SC_PERSON_PAINTS] = {false};
    for (int m = 0; materials && materials->type == SC_JSON_ARRAY && m < materials->count; m++) {
        const sc_json *extras = sc_json_get(materials->items[m], "extras");
        const sc_json *name = sc_json_get(extras, "paint"), *srgb = sc_json_get(extras, "srgb");
        int paint = -1;
        for (int k = 0; name && name->type == SC_JSON_STRING && k < SC_PERSON_PAINTS && paint < 0; k++) {
            paint = strcmp(name->string, sc_person_paint_names[k]) == 0 ? k : -1;
        }
        bool ok = paint >= 0 && srgb && srgb->type == SC_JSON_ARRAY && srgb->count == 3;
        for (int k = 0; ok && k < 3; k++) {
            ok = srgb->items[k]->type == SC_JSON_NUMBER;
        }
        for (int k = 0; ok && k < 3; k++) {
            out->colours[paint][k] = (float)srgb->items[k]->number;
        }
        seen[paint < 0 ? 0 : paint] |= ok;
    }
    if (!seen[FC_PAINT_SOLE]) {
        fc_figure_sole_colour(out->colours[FC_PAINT_SHOES], out->colours[FC_PAINT_SOLE]);
    }
    for (int k = 0; k < FC_PAINT_SOLE; k++) {
        if (!seen[k]) {
            return false;
        }
    }
    return true;
}

/// AudioPalette's inputs, from the audio recipes the bake recorded: a role without one has none.
static void audio_from_json(const sc_json *audio, sc_audio_recipe out[SC_AUDIO_ROLES]) {
    for (int r = 0; r < SC_AUDIO_ROLES; r++) {
        const sc_json *entry = audio && audio->type == SC_JSON_OBJECT ? sc_json_get(audio, sc_audio_role_names[r]) : NULL;
        if (entry && entry->type == SC_JSON_OBJECT) {
            out[r] = sc_audio_recipe_read(r, entry);
        } else {
            memset(&out[r], 0, sizeof out[r]);
        }
    }
}

/// The same from the package's own recipes (ResolvedSkin.recipe).
static void audio_from_package(const sc_package *p, sc_audio_recipe out[SC_AUDIO_ROLES]) {
    for (int r = 0; r < SC_AUDIO_ROLES; r++) {
        const sc_json *recipe = sc_package_recipe(p, sc_audio_role_names[r], NULL);
        if (recipe) {
            out[r] = sc_audio_recipe_read(r, sc_json_get(recipe, "parameters"));
        } else {
            memset(&out[r], 0, sizeof out[r]);
        }
    }
}

bool sc_cast_package_read(const char *assets_dir, sc_cast_package *out, char *error, size_t size) {
    memset(out, 0, sizeof *out);
    char path[1024], why[256];
    snprintf(path, sizeof path, "%s/assets.json", assets_dir);
    sc_json *manifest = sc_json_read_file(path, why, sizeof why);
    if (!manifest) {
        return failf(error, size, path, why);
    }
    const sc_json *cast = sc_json_get(manifest, "cast"), *people = cast ? sc_json_get(cast, "people") : NULL;
    const sc_json *constructed = cast ? sc_json_get(cast, "constructed") : NULL, *companions = cast ? sc_json_get(cast, "companions") : NULL;
    const sc_json *seat = cast ? sc_json_get(cast, "seat") : NULL;
    bool ok = people && people->type == SC_JSON_OBJECT && constructed && companions && seat && seat->type == SC_JSON_STRING;
    if (!ok) {
        sc_json_free(manifest);
        return failf(error, size, path, "no cast this presentation reads");
    }
    out->companions = (int)companions->integer;
    const sc_json *venue = sc_json_get(constructed, "venue"), *ride = sc_json_get(constructed, "ride"), *props = sc_json_get(constructed, "props");
    out->constructed_venue = venue && venue->boolean;
    out->constructed_ride = ride && ride->boolean;
    out->constructed_props = props && props->boolean;
    out->rounded_seat = strcmp(seat->string, "rounded") == 0;
    if (!looks_from_json(cast, out)) {
        sc_json_free(manifest);
        return failf(error, size, path, "no looks for the marks and the thought cloud in its cast");
    }
    if (!board_from_json(sc_json_get(manifest, "board"), out->constructed_props, &out->board)) {
        sc_json_free(manifest);
        return failf(error, size, path, "no looks for the board's close-ups");
    }
    audio_from_json(sc_json_get(manifest, "audio"), out->audio);
    for (int r = 0; ok && r < people->count; r++) {
        int role = sc_cast_role_named(people->keys[r]);
        const sc_json *list = people->items[r];
        if (role < 0 || list->type != SC_JSON_ARRAY || list->count > SC_CAST_VARIANTS) {
            ok = failf(error, size, path, "a people role this presentation does not know");
            break;
        }
        for (int i = 0; ok && i < list->count; i++) {
            snprintf(path, sizeof path, "%s/person-%s.glb", assets_dir, list->items[i]->string);
            size_t n = 0;
            unsigned char *bytes = read_whole(path, &n);
            sc_glb_file g;
            if (!bytes || !sc_glb_read(bytes, n, &g, why, sizeof why)) {
                ok = failf(error, size, path, bytes ? why : "cannot read it");
                free(bytes);
                break;
            }
            const sc_json *person = sc_json_get(sc_json_get(sc_json_get(g.json, "asset"), "extras"), "person");
            ok = person && sc_person_from_extras(person, &out->people[role][i], why, sizeof why);
            if (!ok) {
                failf(error, size, path, person ? why : "no person in its extras");
            } else if (!(ok = person_colours(g.json, &out->people[role][i]))) {
                failf(error, size, path, "a person without its colours on its materials");
            }
            sc_glb_file_free(&g);
            free(bytes);
        }
        out->count[role] = ok ? list->count : 0;
    }
    sc_json_free(manifest);
    out->adult_height = adult_height(out);
    return ok;
}

static bool constructed_role(const sc_package *p, const char *role) {
    const sc_json *r = sc_package_recipe(p, role, NULL);
    const sc_json *pattern = r ? sc_json_get(sc_json_get(r, "parameters"), "pattern") : NULL;
    return pattern && pattern->type == SC_JSON_STRING && strcmp(pattern->string, "constructed") == 0;
}

bool sc_cast_package_load(const sc_package *p, sc_cast_package *out, char *error, size_t size) {
    memset(out, 0, sizeof *out);
    for (int r = 0; r < SC_CAST_ROLES; r++) {
        int n = sc_person_count(p, sc_cast_role_names[r]);
        if (n > SC_CAST_VARIANTS) {
            return failf(error, size, sc_cast_role_names[r], "more variants than this presentation keeps");
        }
        for (int i = 0; i < n; i++) {
            if (!sc_person_load(p, sc_cast_role_names[r], i, &out->people[r][i], error, size)) {
                return false;
            }
        }
        out->count[r] = n;
    }
    const sc_json *row = sc_package_recipe(p, "venue.seat", NULL);
    const sc_json *count = row ? sc_json_get(sc_json_get(row, "parameters"), "count") : NULL;
    out->companions = (int)(count && count->type == SC_JSON_NUMBER ? count->number : 480);
    out->constructed_venue = constructed_role(p, "venue.shell");
    out->constructed_ride = constructed_role(p, "ride.vehicle");
    out->constructed_props = constructed_role(p, "prop.hotDog");
    const sc_json *support = sc_package_recipe(p, "support.seat", NULL);
    const sc_json *style = support ? sc_json_get(support, "style") : NULL;
    out->rounded_seat = !(style && style->type == SC_JSON_STRING && strcmp(style->string, "stacked") == 0);
    out->adult_height = adult_height(out);
    looks_from_package(p, out);
    sc_board_looks_load(p, out->constructed_props, &out->board);
    audio_from_package(p, out->audio);
    return true;
}

int sc_cast_variant(const sc_cast_package *p, int role, int64_t seed, int64_t instance, const char *name_space) {
    if (role < 0 || role >= SC_CAST_ROLES || p->count[role] == 0) {
        return -1;
    }
    char channel[64];
    snprintf(channel, sizeof channel, "variant.%s", name_space);
    return sc_variation_pick(p->count[role], seed, sc_cast_role_names[role], instance, channel);
}

const sc_person *sc_cast_person(const sc_cast_package *p, int role, int variant) {
    if (role < 0 || role >= SC_CAST_ROLES || variant < 0 || variant >= p->count[role]) {
        return NULL;
    }
    return &p->people[role][variant];
}

// MARK: CrowdCast

const int sc_accessible_seats[SC_ACCESSIBLE_SEATS] = {6, 38};

int sc_crowd_age_role(int64_t seed, int index) {
    double u = sc_variation_unit(seed, "spectator", index, "age");
    if (u < SC_CAST_CHILD_BELOW) {
        return SC_ROLE_CHILD;
    }
    if (u < SC_CAST_TEEN_BELOW) {
        return SC_ROLE_TEEN;
    }
    if (u < SC_CAST_ADULT_BELOW) {
        return SC_ROLE_ADULT;
    }
    return SC_ROLE_OLDER_ADULT;
}

void sc_crowd_cast_make(sc_crowd_cast *out, const sc_cast_package *p, int64_t seed, const sc_stands *stands) {
    int count = stands->row_count * stands->seats;
    out->count = 0;
    out->members = calloc(count > 0 ? (size_t)count : 1, sizeof *out->members);
    for (int i = 0; i < count; i++) {
        int role = sc_crowd_age_role(seed, i);
        bool wheelchair = false;
        for (int k = 0; i < stands->seats && k < SC_ACCESSIBLE_SEATS; k++) {
            wheelchair = wheelchair || sc_accessible_seats[k] == i;
        }
        int variant = sc_cast_variant(p, role, seed, i, "interactive");
        if (variant < 0) {
            // skin.people.values.first?.first: any variant the package has, when the role has none.
            for (int r = 0; variant < 0 && r < SC_CAST_ROLES; r++) {
                if (p->count[r] > 0) {
                    role = r, variant = 0;
                }
            }
            if (variant < 0) {
                continue;
            }
        }
        sc_cast_member m = {i, role, variant, wheelchair};
        out->members[out->count++] = m;
    }
}

void sc_crowd_cast_free(sc_crowd_cast *c) {
    free(c->members);
    c->members = NULL;
    c->count = 0;
}

const sc_cast_member *sc_crowd_cast_member(const sc_crowd_cast *c, int index) {
    if (index >= 0 && index < c->count && c->members[index].index == index) {
        return &c->members[index];
    }
    for (int k = 0; k < c->count; k++) {
        if (c->members[k].index == index) {
            return &c->members[k];
        }
    }
    return NULL;
}

// MARK: FamilyConfiguration

const char *const sc_family_names[SC_FAMILIES] = {"adultAndChild", "siblingsWithCarer", "adults", "multigenerational", "largeFamily"};

static int roles(int out[4], int n, int a, int b, int c, int d) {
    int all[4] = {a, b, c, d};
    for (int k = 0; k < n; k++) {
        out[k] = all[k];
    }
    return n;
}

int sc_family_companions(int configuration, int m, int variety, int out[4]) {
    const int C = SC_ROLE_CHILD, T = SC_ROLE_TEEN, A = SC_ROLE_ADULT, O = SC_ROLE_OLDER_ADULT;
    bool even = variety % 2 == 0;
    switch (configuration) {
    case SC_FAMILY_ADULT_AND_CHILD:
        if (m == C) {
            return roles(out, 1, A, 0, 0, 0);
        }
        if (m == A) {
            return roles(out, 1, C, 0, 0, 0);
        }
        break;
    case SC_FAMILY_SIBLINGS_WITH_CARER:
        if (m == C) {
            return roles(out, 2, even ? C : T, A, 0, 0);
        }
        if (m == T) {
            return roles(out, 2, C, even ? A : O, 0, 0);
        }
        break;
    case SC_FAMILY_ADULTS:
        if (m == A) {
            return even ? roles(out, 1, A, 0, 0, 0) : roles(out, 2, A, O, 0, 0);
        }
        if (m == O) {
            return even ? roles(out, 1, O, 0, 0, 0) : roles(out, 2, A, A, 0, 0);
        }
        break;
    case SC_FAMILY_MULTIGENERATIONAL:
        if (m == C || m == T) {
            return roles(out, 2, A, O, 0, 0);
        }
        if (m == A) {
            return even ? roles(out, 2, O, C, 0, 0) : roles(out, 3, O, C, C, 0);
        }
        if (m == O) {
            return roles(out, 2, A, C, 0, 0);
        }
        break;
    case SC_FAMILY_LARGE:
        if (m == C) {
            return roles(out, 4, C, T, A, A);
        }
        if (m == T) {
            return roles(out, 4, C, C, A, A);
        }
        if (m == A) {
            return roles(out, 4, A, T, C, C);
        }
        break;
    default:
        break;
    }
    return -1;
}

// MARK: VenueLayout

float sc_venue_pitch(const sc_stands *stands, int row) {
    return (float)(2 * M_PI * sc_fixed_to_double(stands->rows[row].radius) / (double)stands->seats);
}

sc_figure sc_venue_seat(const sc_stands *stands, int row, float arc) {
    const sc_stand_row *r = &stands->rows[row];
    double radius = sc_fixed_to_double(r->radius);
    double turns = sc_fixed_to_double(stands->start) - (double)arc / (2 * M_PI * radius);
    double a = turns * 2 * M_PI;
    double x = sc_fixed_to_double(stands->centre.x) + radius * sin(a);
    double z = sc_fixed_to_double(stands->centre.z) + radius * cos(a);
    sc_figure f = {sc_fixed_from_double(x), r->base, sc_fixed_from_double(z), r->base + stands->head_height, r->base + stands->torso_height,
                   stands->head_r, stands->torso_r};
    return f;
}

float sc_venue_rightward(const sc_stands *stands) {
    sc_figure a = sc_venue_seat(stands, 0, 0), b = sc_venue_seat(stands, 0, 1);
    sc_v3f forward = sc_fan_facing(&a);
    sc_v3f right = cross(forward, V(0, 1, 0));
    sc_v3f along = sub(sc_scene(sc_figure_head(&b)), sc_scene(sc_figure_head(&a)));
    return dot(along, right) >= 0 ? 1 : -1;
}

int sc_venue_reservations(const sc_stands *stands, const int *accessible, int accessible_count, sc_reservation *out, int cap) {
    int n = 0;
    float rightward = sc_venue_rightward(stands);
    for (int row = 0; row < stands->row_count; row++) {
        float pitch = sc_venue_pitch(stands, row);
        for (int k = SC_VENUE_AISLE_EVERY / 2 - 1; k < stands->seats; k += SC_VENUE_AISLE_EVERY) {
            float mid = ((float)k + 0.5f) * pitch;
            if (out && n < cap) {
                sc_reservation r = {SC_RESERVATION_AISLE, row, mid - SC_VENUE_AISLE_HALF_WIDTH, mid + SC_VENUE_AISLE_HALF_WIDTH};
                out[n] = r;
            }
            n++;
        }
    }
    // Each bay keeps clear, seat-free space on its occupant's right.
    float pitch = sc_venue_pitch(stands, 0);
    for (int i = 0; i < accessible_count; i++) {
        int k = accessible[i];
        if (k >= stands->seats) {
            continue;
        }
        float centre = (float)k * pitch;
        float edge = centre + rightward * (SC_VENUE_BAY_CHAIR + SC_VENUE_BAY_CLEAR);
        if (out && n < cap) {
            sc_reservation r = {SC_RESERVATION_BAY, 0, fmin_s(centre, edge), fmax_s(centre, edge)};
            out[n] = r;
        }
        n++;
    }
    return n;
}

static bool clashes(const sc_venue_layout *v, int row, float arc) {
    for (int i = 0; i < v->reservation_count; i++) {
        const sc_reservation *r = &v->reservations[i];
        if (r->row == row && arc + SC_VENUE_SEAT_PITCH / 2 > r->from && arc - SC_VENUE_SEAT_PITCH / 2 < r->to) {
            return true;
        }
    }
    return false;
}

void sc_venue_layout_make(sc_venue_layout *out, const sc_cast_package *p, const sc_crowd_cast *cast, int64_t seed, const sc_stands *stands) {
    memset(out, 0, sizeof *out);
    int reserved = sc_venue_reservations(stands, sc_accessible_seats, SC_ACCESSIBLE_SEATS, NULL, 0);
    out->reservations = calloc(reserved > 0 ? (size_t)reserved : 1, sizeof *out->reservations);
    out->reservation_count = sc_venue_reservations(stands, sc_accessible_seats, SC_ACCESSIBLE_SEATS, out->reservations, reserved);
    out->groups = calloc(cast->count > 0 ? (size_t)cast->count : 1, sizeof *out->groups);
    float rightward = sc_venue_rightward(stands);
    const char *channel = "venue.group";
    // Choose each group's mix from the seed, then make sure every requested mix appears at least once.
    int *chosen = malloc(sizeof(int) * (size_t)(cast->count > 0 ? cast->count : 1));
    int none[4];
    for (int m = 0; m < cast->count; m++) {
        const sc_cast_member *member = &cast->members[m];
        int options[SC_FAMILIES], n = 0;
        for (int c = 0; c < SC_FAMILIES; c++) {
            if (sc_family_companions(c, member->role, 0, none) >= 0) {
                options[n++] = c;
            }
        }
        chosen[m] = n > 0 ? options[sc_variation_pick(n, seed, channel, member->index, "configuration")] : -1;
    }
    for (int configuration = 0; configuration < SC_FAMILIES; configuration++) {
        bool present = false;
        int counts[SC_FAMILIES] = {0};
        for (int m = 0; m < cast->count; m++) {
            present = present || chosen[m] == configuration;
            if (chosen[m] >= 0) {
                counts[chosen[m]]++;
            }
        }
        if (present) {
            continue;
        }
        for (int m = 0; m < cast->count; m++) {
            const sc_cast_member *member = &cast->members[m];
            if (chosen[m] >= 0 && !member->wheelchair && sc_family_companions(configuration, member->role, 0, none) >= 0 && counts[chosen[m]] > 1) {
                chosen[m] = configuration;
                break;
            }
        }
    }
    // The package bounds how many neighbours it may add; past that, groups are shortened.
    int budget = p->companions, seated = 0;
    for (int m = 0; m < cast->count; m++) {
        const sc_cast_member *member = &cast->members[m];
        int row = member->index / stands->seats, k = member->index % stands->seats;
        if (row >= stands->row_count || chosen[m] < 0) {
            continue;
        }
        sc_seating_group *g = &out->groups[out->group_count++];
        memset(g, 0, sizeof *g);
        g->member = member->index;
        g->configuration = chosen[m];
        float pitch = sc_venue_pitch(stands, row);
        float home = (float)k * pitch;
        float limit = pitch / 2 - SC_VENUE_GROUP_GAP;
        int variety = sc_variation_pick(2, seed, channel, member->index, "variety");
        int wanted[4];
        int count = sc_family_companions(g->configuration, member->role, variety, wanted);
        // A wheelchair user's companions sit on the side away from the bay.
        bool bay = member->wheelchair;
        bool two_sided = !bay && sc_variation_pick(2, seed, channel, member->index, "sides") == 1;
        float first_side = bay ? -1 : (sc_variation_pick(2, seed, channel, member->index, "side") == 0 ? 1 : -1);
        int depth_right = 0, depth_left = 0;
        for (int position = 0; position < count; position++) {
            float side = two_sided ? (position % 2 == 0 ? first_side : -first_side) : first_side;
            int step = (side > 0 ? depth_right : depth_left) + 1;
            float offset = side * (float)step * SC_VENUE_SEAT_PITCH;
            float arc = home + rightward * offset;
            if (!(fabsf(offset) + SC_VENUE_SEAT_PITCH / 2 <= limit) || clashes(out, row, arc) || !(seated < budget)) {
                g->skipped++;
                continue;
            }
            if (side > 0) {
                depth_right = step;
            } else {
                depth_left = step;
            }
            int instance = member->index * 8 + position;
            int variant = sc_cast_variant(p, wanted[position], seed, instance, "companion");
            if (variant < 0) {
                g->skipped++;
                continue;
            }
            float turn = SC_VENUE_TURN_BASE + SC_VENUE_TURN_SPREAD * (float)sc_variation_unit(seed, channel, instance, "yaw");
            // A side-by-side repeat of the artwork beside it (the member, or the companion before it on this side) turns
            // twice as far toward the member and looks at them (chapter 24): the person stays in place.
            const char *beside = "";
            if (step == 1) {
                beside = p->people[member->role][member->variant].variant;
            } else {
                for (int c = g->companion_count - 1; c >= 0; c--) {
                    if ((g->companions[c].offset > 0) == (offset > 0)) {
                        beside = p->people[g->companions[c].role][g->companions[c].variant].variant;
                        break;
                    }
                }
            }
            bool repeats = strcmp(p->people[wanted[position]][variant].variant, beside) == 0;
            sc_companion *c = &g->companions[g->companion_count++];
            c->group = member->index;
            c->position = position;
            c->role = wanted[position];
            c->variant = variant;
            c->seat = sc_venue_seat(stands, row, arc);
            c->offset = offset;
            c->yaw = (offset > 0 ? turn : -turn) * (repeats ? 2 : 1);
            c->gaze[0] = repeats ? (offset > 0 ? -0.7f : 0.7f) : 0;
            c->gaze[1] = repeats ? 0.1f : 0;
            seated++;
        }
        bool right = false, left = false;
        for (int c = 0; c < g->companion_count; c++) {
            right = right || g->companions[c].offset > 0;
            left = left || !(g->companions[c].offset > 0);
        }
        g->two_sided = two_sided && right && left;
    }
    free(chosen);
}

void sc_venue_layout_free(sc_venue_layout *v) {
    free(v->groups);
    free(v->reservations);
    memset(v, 0, sizeof *v);
}

const sc_seating_group *sc_venue_group(const sc_venue_layout *v, int member) {
    for (int g = 0; g < v->group_count; g++) {
        if (v->groups[g].member == member) {
            return &v->groups[g];
        }
    }
    return NULL;
}

int sc_venue_companion_count(const sc_venue_layout *v) {
    int n = 0;
    for (int g = 0; g < v->group_count; g++) {
        n += v->groups[g].companion_count;
    }
    return n;
}

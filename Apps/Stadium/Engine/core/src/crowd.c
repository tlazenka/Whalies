// CrowdCore: Stands.swift, Camera.swift, Scope.swift, FanThought.swift, Crowd.swift and HotDog.swift.

#include "stadium/crowd.h"

#include <stdlib.h>
#include <string.h>

// MARK: Stands

// The stadium's rows as {radius, base} in metres, checked against this build's capacity when it compiles.
static const double stadium_rows[][2] = {{70.0, 2.0}, {74.0, 4.5}, {78.0, 7.0}};
SC_FITS(SC_COUNT(stadium_rows), SC_STANDS_MAX_ROWS, "the stadium's stand rows");

void sc_stands_stadium(sc_stands *s) {
    memset(s, 0, sizeof(*s));
    s->centre = sc_g(0, sc_fixed_from_double(45.0));
    s->row_count = (int)SC_COUNT(stadium_rows);
    for (int r = 0; r < s->row_count; r++) {
        s->rows[r] = (sc_stand_row){sc_fixed_from_double(stadium_rows[r][0]), sc_fixed_from_double(stadium_rows[r][1])};
    }
    s->seats = 64;
    s->start = 2 * SC_QUARTER;
    s->head_height = sc_fixed_from_double(1.4);
    s->torso_height = sc_fixed_from_double(0.8);
    s->head_r = sc_fixed_from_double(0.25);
    s->torso_r = sc_fixed_from_double(0.45);
}

bool sc_stands_equal(const sc_stands *a, const sc_stands *b) {
    if (a->row_count != b->row_count) {
        return false;
    }
    for (int i = 0; i < a->row_count; i++) {
        if (a->rows[i].radius != b->rows[i].radius || a->rows[i].base != b->rows[i].base) {
            return false;
        }
    }
    return a->centre.x == b->centre.x && a->centre.z == b->centre.z && a->seats == b->seats && a->start == b->start
           && a->head_height == b->head_height && a->torso_height == b->torso_height && a->head_r == b->head_r && a->torso_r == b->torso_r;
}

sc_fixed sc_stands_bearing(const sc_stands *s, int seat) { return sc_turn_normalize(s->start - (int64_t)seat * (SC_TURN / s->seats)); }

int sc_stands_figures(const sc_stands *s, sc_figure *out, int cap) {
    int total = s->row_count * s->seats;
    if (!out) {
        return total;
    }
    int at = 0;
    for (int r = 0; r < s->row_count; r++) {
        sc_stand_row row = s->rows[r];
        for (int k = 0; k < s->seats; k++) {
            sc_fixed a = sc_stands_bearing(s, k);
            if (at < cap) {
                sc_figure f = {s->centre.x + sc_mul(row.radius, sc_sin(a)), row.base, s->centre.z + sc_mul(row.radius, sc_cos(a)),
                               row.base + s->head_height, row.base + s->torso_height, s->head_r, s->torso_r};
                out[at] = f;
            }
            at++;
        }
    }
    return total;
}

// MARK: Camera

sc_camera_basis sc_camera_basis_looking_at(const sc_camera *c, sc_vec3 target) {
    sc_vec3 d = sc_v3_sub(target, c->eye);
    sc_fixed length = sc_sqrt(sc_v3_dot(d, d));
    sc_vec3 f = sc_v3(sc_div(d.x, length), sc_div(d.y, length), sc_div(d.z, length));
    sc_fixed rl = sc_sqrt(sc_mul(f.z, f.z) + sc_mul(f.x, f.x));
    sc_vec3 r = sc_v3(sc_div(f.z, rl), 0, sc_div(-f.x, rl));
    sc_vec3 u = sc_v3(sc_mul(f.y, r.z) - sc_mul(f.z, r.y), sc_mul(f.z, r.x) - sc_mul(f.x, r.z), sc_mul(f.x, r.y) - sc_mul(f.y, r.x));
    sc_camera_basis b = {f, r, u};
    return b;
}

bool sc_camera_frames(const sc_camera *c, sc_vec3 point, const sc_camera_basis *b) {
    sc_vec3 v = sc_v3_sub(point, c->eye);
    sc_fixed fc = sc_v3_dot(v, b->forward);
    if (fc <= 0 || c->range < fc) {
        return false;
    }
    return sc_abs(sc_v3_dot(v, b->right)) <= sc_mul(fc, c->tan_half_h) && sc_abs(sc_v3_dot(v, b->up)) <= sc_mul(fc, c->tan_half_v);
}

// MARK: Relative aiming

sc_fixed sc_aim_drag(int64_t k, sc_fixed s) { return k >= 0 ? (k * SC_ONE + s - 1) / s : -(((-k) * SC_ONE) / s); }

sc_aim_input sc_aim_move(int64_t k_yaw, int64_t k_pitch, sc_fixed sensitivity, int mag) {
    sc_aim_input in = {SC_AIM_MOVED, sc_aim_drag(k_yaw, sensitivity), sc_aim_drag(-k_pitch, sensitivity), mag};
    return in;
}

bool sc_scope_step(sc_scope *s, const sc_aim_parameters *p, const sc_aim_input *input) {
    int mag = input->mag < 0 ? 0 : input->mag;
    s->mag = mag < p->magnification_count - 1 ? mag : p->magnification_count - 1;
    bool fire = false;
    switch (input->phase) {
        case SC_AIM_BEGAN:
            s->holding = true;
            break;
        case SC_AIM_MOVED:
            if (s->holding) {
                sc_fixed sensitivity = p->sensitivity[s->mag];
                s->yaw = sc_turn_normalize(s->yaw + sc_mul(input->dx, sensitivity));
                s->pitch = sc_clamp(s->pitch - sc_mul(input->dy, sensitivity), -p->pitch_limit, p->pitch_limit);
            }
            break;
        case SC_AIM_ENDED:
            if (s->holding) {
                fire = true;
            }
            s->holding = false;
            break;
        case SC_AIM_CANCELLED:
            s->holding = false;
            break;
        case SC_AIM_NONE:
            break;
    }
    return fire;
}

// MARK: Thoughts

const char *sc_symbol_label(int symbol) {
    switch (symbol) {
        case SC_SYMBOL_HOT_DOG:
            return "hot dog";
        case SC_SYMBOL_BASEBALL:
            return "baseball";
        case SC_SYMBOL_MUSIC:
            return "music";
        default:
            return "mustard";
    }
}

int sc_symbol_draw(sc_rng *rng, int variation, int hot_dog_percent) {
    // Version 6 used the low bit. Taking the roll modulo 100 preserves that bit.
    int roll = (int)sc_rng_below(rng, 100);
    if (hot_dog_percent == SC_V6_HOT_DOG_PERCENT ? roll % 2 == 0 : roll < hot_dog_percent) {
        return SC_SYMBOL_HOT_DOG;
    }
    static const int others[3] = {SC_SYMBOL_BASEBALL, SC_SYMBOL_MUSIC, SC_SYMBOL_MUSTARD};
    int index = (variation % 3 + 3) % 3;
    return others[index];
}

sc_fan_thought sc_fan_thought_make(int figure, int start, int end, int spin_ticks, int symbol) {
    sc_fan_thought t = {figure, start, end, spin_ticks > 0 ? spin_ticks : 0, symbol};
    return t;
}

int sc_fan_thought_phase(const sc_fan_thought *t, int tick) {
    if (!(tick < t->end)) {
        return -1;
    }
    if (t->start - t->spin_ticks <= tick && tick < t->start) {
        return SC_PHASE_SPINNING;
    }
    if (t->start <= tick && tick < t->end) {
        return sc_symbol_requires_hot_dog(t->symbol) ? SC_PHASE_REQUESTING : SC_PHASE_WATCHING;
    }
    return -1;
}

// Four hot dogs in ten slots match the new-game odds. The reel is cosmetic, the draw above sets the outcome.
static const int reel[] = {
    SC_SYMBOL_HOT_DOG, SC_SYMBOL_BASEBALL, SC_SYMBOL_MUSIC,
    SC_SYMBOL_HOT_DOG, SC_SYMBOL_MUSIC, SC_SYMBOL_MUSTARD,
    SC_SYMBOL_HOT_DOG, SC_SYMBOL_MUSTARD,
    SC_SYMBOL_HOT_DOG, SC_SYMBOL_BASEBALL,
};

bool sc_fan_thought_frame(const sc_fan_thought *t, int tick, sc_thought_frame *out) {
    int phase = sc_fan_thought_phase(t, tick);
    if (phase < 0) {
        return false;
    }
    if (phase != SC_PHASE_SPINNING) {
        sc_thought_frame f = {t->symbol, t->symbol, 0, false};
        *out = f;
        return true;
    }
    int remaining = t->start - tick;
    // Count backward from the reveal so every lead duration lands on the final symbol.
    static const int final_durations[4] = {24, 18, 12, 9};
    int boundary = 0, transitions = 0, duration = 6;
    while (boundary < remaining) {
        duration = transitions < 4 ? final_durations[transitions] : 6;
        boundary += duration;
        transitions += 1;
    }
    int landing;
    switch (t->symbol) {
        // Vary the stop without consuming another random draw.
        case SC_SYMBOL_HOT_DOG: {
            static const int stops[] = {0, 3, 6, 8};
            landing = stops[(unsigned)t->figure % 4];
            break;
        }
        case SC_SYMBOL_BASEBALL:
            landing = 1;
            break;
        case SC_SYMBOL_MUSIC:
            landing = 2;
            break;
        default:
            landing = 5;
            break;
    }
    const int slots = (int)(sizeof reel / sizeof reel[0]);
    int index = ((landing - transitions) % slots + slots) % slots;
    sc_thought_frame f = {reel[index], reel[(index + 1) % slots], (double)(boundary - remaining) / (double)duration, true};
    *out = f;
    return true;
}

bool sc_fan_thought_called_off(const sc_fan_thought *t, int tick, int duration) {
    return t->start - t->spin_ticks < tick + duration && tick < t->end;
}

// MARK: Crowd

const char *sc_crowd_state_title(int state) {
    switch (state) {
        case SC_CROWD_SEATED:
            return "seated";
        case SC_CROWD_THINKING:
            return "thinking";
        case SC_CROWD_WANTING_HOT_DOG:
            return "wants a hot dog";
        case SC_CROWD_WATCHING:
            return "watching";
        case SC_CROWD_CATCHING:
            return "catching";
        default:
            return "struck";
    }
}

void sc_crowd_init(sc_crowd *c, int count, const sc_crowd_parameters *p) {
    c->parameters = *p;
    c->count = count;
    c->states = calloc((size_t)(count > 0 ? count : 1), sizeof(int));
    c->remaining = calloc((size_t)(count > 0 ? count : 1), sizeof(int));
}

void sc_crowd_free(sc_crowd *c) {
    free(c->states);
    free(c->remaining);
    c->states = c->remaining = NULL;
    c->count = 0;
}

static int state_of_phase(int phase) {
    switch (phase) {
        case SC_PHASE_SPINNING:
            return SC_CROWD_THINKING;
        case SC_PHASE_REQUESTING:
            return SC_CROWD_WANTING_HOT_DOG;
        case SC_PHASE_WATCHING:
            return SC_CROWD_WATCHING;
        default:
            return SC_CROWD_SEATED;
    }
}

void sc_crowd_step(sc_crowd *c, const bool *struck, const bool *caught, int (*phase)(void *context, int figure), void *context) {
    for (int i = 0; i < c->count; i++) {
        if (struck && struck[i]) {
            c->states[i] = SC_CROWD_STRUCK;
            c->remaining[i] = c->parameters.strike_ticks;
            continue;
        }
        if (caught && caught[i]) {
            c->states[i] = SC_CROWD_CATCHING;
            c->remaining[i] = c->parameters.catch_ticks;
            continue;
        }
        if (c->remaining[i] > 0) {
            c->remaining[i] -= 1;
            if (c->remaining[i] > 0) {
                continue;
            }
            c->states[i] = SC_CROWD_SEATED;
        }
        c->states[i] = state_of_phase(phase ? phase(context, i) : -1);
    }
}

void sc_crowd_digest_mix(sc_digest *d, const int *states, int count) {
    for (int i = 0; i < count; i++) {
        sc_digest_mix(d, states[i]);
    }
}

// MARK: Hot dogs

bool sc_ray_sphere(sc_vec3 origin, sc_vec3 d, sc_vec3 centre, sc_fixed radius, sc_fixed *distance) {
    sc_vec3 v = sc_v3_sub(centre, origin);
    sc_fixed tca = sc_v3_dot(v, d);
    if (tca <= 0) {
        return false;
    }
    sc_vec3 m = sc_v3_sub(v, sc_v3_scaled(d, tca));
    sc_fixed d2 = sc_v3_dot(m, m);
    sc_fixed r2 = sc_mul(radius, radius);
    if (r2 < d2) {
        return false;
    }
    *distance = tca - sc_sqrt(r2 - d2);
    return true;
}

bool sc_first_hit(sc_vec3 origin, sc_vec3 direction, const sc_figure *figures, int count, sc_fixed grow, const bool *skip, sc_hit *out) {
    bool found = false;
    sc_hit best = {0, 0, 0};
    for (int i = 0; i < count; i++) {
        if (skip && skip[i]) {
            continue;
        }
        const sc_figure *f = &figures[i];
        sc_vec3 centres[2] = {sc_figure_head(f), sc_figure_torso(f)};
        sc_fixed radii[2] = {f->head_r + grow, f->torso_r + grow};
        for (int part = 0; part < 2; part++) {
            sc_fixed dist;
            if (sc_ray_sphere(origin, direction, centres[part], radii[part], &dist) && (!found || dist < best.distance)) {
                best.figure = i;
                best.part = part;
                best.distance = dist;
                found = true;
            }
        }
    }
    if (found && out) {
        *out = best;
    }
    return found;
}

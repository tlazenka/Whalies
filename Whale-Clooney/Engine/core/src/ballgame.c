// BallgameCore: Ballgame.swift. The season table itself is generated into season2026.c.

#include "stadium/ballgame.h"

#include <stdio.h>
#include <string.h>

const char *const sc_ballgame_kinds[7] = {"throwing", "fielding", "pickoff", "missed catch", "catcher interference", "dropped foul",
                                          "interference"};
const char *const sc_ballgame_positions[9] = {"P", "C", "1B", "2B", "3B", "SS", "LF", "CF", "RF"};

const sc_ballgame_record *sc_ballgame_record_find(int game_pk) {
    for (int i = 0; i < sc_season2026_count; i++) {
        if (sc_season2026[i].game_pk == game_pk) {
            return &sc_season2026[i];
        }
    }
    return NULL;
}

int sc_ballgame_halves(const sc_ballgame_record *r, sc_half *out, int cap) {
    int at = 0;
    for (int i = 0; i < r->inning_count; i++) {
        if (out && at < cap) {
            out[at] = (sc_half){i + 1, 0, r->innings[i][0]};
        }
        at++;
        if (r->innings[i][1] >= 0) {
            if (out && at < cap) {
                out[at] = (sc_half){i + 1, 1, r->innings[i][1]};
            }
            at++;
        }
    }
    return at;
}

int sc_ballgame_errors_in(const sc_ballgame_record *r, int inning, int half, int *out, int cap) {
    int at = 0;
    for (int i = 0; i < r->error_count; i++) {
        if (r->errors[i].inning == inning && r->errors[i].half == half) {
            if (out && at < cap) {
                out[at] = i;
            }
            at++;
        }
    }
    return at;
}

void sc_ballgame_score_before(const sc_ballgame_record *r, int half_index, int *away, int *home) {
    sc_half halves[SC_BALLGAME_MAX_HALVES];
    int n = sc_ballgame_halves(r, halves, SC_BALLGAME_MAX_HALVES);
    int limit = half_index < 0 ? 0 : (half_index < n ? half_index : n);
    *away = *home = 0;
    for (int i = 0; i < limit; i++) {
        if (halves[i].half == 0) {
            *away += halves[i].runs;
        } else {
            *home += halves[i].runs;
        }
    }
}

int sc_ballgame_half_index(const sc_ballgame_record *r, int inning, int half) {
    sc_half halves[SC_BALLGAME_MAX_HALVES];
    int n = sc_ballgame_halves(r, halves, SC_BALLGAME_MAX_HALVES);
    for (int i = 0; i < n; i++) {
        if (halves[i].inning == inning && halves[i].half == half) {
            return i;
        }
    }
    return -1;
}

void sc_ballgame_ordinal(int n, char *out, size_t size) {
    const char *suffix;
    int hundred = n % 100, ten = n % 10;
    if (hundred >= 11 && hundred <= 13) {
        suffix = "th";
    } else if (ten == 1) {
        suffix = "st";
    } else if (ten == 2) {
        suffix = "nd";
    } else if (ten == 3) {
        suffix = "rd";
    } else {
        suffix = "th";
    }
    snprintf(out, size, "%d%s", n, suffix);
}

void sc_half_inning_title(int inning, int half, char *out, size_t size) {
    char ordinal[24];
    sc_ballgame_ordinal(inning, ordinal, sizeof ordinal);
    snprintf(out, size, "%s of the %s", half == 0 ? "top" : "bottom", ordinal);
}

/// Match a replay from the first pitch, including runs and errors before this point.
static void fast_forward(sc_ballgame *g, int half_index, int k) {
    if (half_index == 0 && k == 0) {
        return;
    }
    for (int i = 0; i <= half_index; i++) {
        sc_half h = g->halves[i];
        if (i < half_index || k > g->parameters.half_inning_ticks - 1) {
            if (h.half == 0) {
                g->away_score += h.runs;
            } else {
                g->home_score += h.runs;
            }
        }
        int n = sc_ballgame_errors_in(g->record, h.inning, h.half, NULL, 0);
        for (int j = 0; j < n; j++) {
            if (i < half_index || (j + 1) * g->parameters.half_inning_ticks / (n + 1) < k) {
                g->fired_errors += 1;
                if (i == half_index) {
                    g->errors_this_half += 1;
                }
            }
        }
    }
    g->half_index = half_index;
    g->ticks_into_half = k;
}

void sc_ballgame_init(sc_ballgame *g, const sc_ballgame_record *record, const sc_ballgame_parameters *parameters) {
    memset(g, 0, sizeof(*g));
    g->record = record;
    g->parameters = *parameters;
    g->half_count = sc_ballgame_halves(record, g->halves, SC_BALLGAME_MAX_HALVES);
    fast_forward(g, parameters->start_half, parameters->start_tick);
}

void sc_ballgame_current(const sc_ballgame *g, int *inning, int *half) {
    sc_half h = g->over ? g->halves[g->half_count - 1] : g->halves[g->half_index];
    *inning = h.inning;
    *half = h.half;
}

static sc_ballgame_event *push(sc_ballgame_snapshot *s, sc_ballgame_event_kind kind, int inning, int half) {
    sc_ballgame_event *e = &s->events[s->event_count < SC_BALLGAME_MAX_EVENTS ? s->event_count : SC_BALLGAME_MAX_EVENTS - 1];
    if (s->event_count < SC_BALLGAME_MAX_EVENTS) {
        s->event_count++;
    }
    memset(e, 0, sizeof(*e));
    e->kind = kind;
    e->inning = inning;
    e->half = half;
    return e;
}

void sc_ballgame_step(sc_ballgame *g, sc_ballgame_snapshot *out) {
    int t = g->tick;
    out->event_count = 0;
    if (!g->over) {
        sc_half h = g->halves[g->half_index];
        int length = g->parameters.half_inning_ticks + g->parameters.break_ticks;
        int k = g->ticks_into_half;
        if (k == 0) {
            push(out, SC_BALLGAME_START, h.inning, h.half);
            g->errors_this_half = 0;
        }
        int errs[64];
        int n = sc_ballgame_errors_in(g->record, h.inning, h.half, errs, 64);
        for (int j = 0; j < n && j < 64; j++) {
            if (k == (j + 1) * g->parameters.half_inning_ticks / (n + 1)) {
                const sc_error_record *rec = &g->record->errors[errs[j]];
                sc_ballgame_event *e = push(out, SC_BALLGAME_ERROR, h.inning, h.half);
                e->index = errs[j];
                e->charged_to_home = rec->charged_to_home;
                e->run_scored = rec->run_scored;
                g->fired_errors += 1;
                g->errors_this_half += 1;
            }
        }
        if (k == g->parameters.half_inning_ticks - 1) {
            if (h.half == 0) {
                g->away_score += h.runs;
            } else {
                g->home_score += h.runs;
            }
            if (h.runs > 0) {
                sc_ballgame_event *e = push(out, SC_BALLGAME_RUNS, h.inning, h.half);
                e->team = h.half == 1 ? 1 : 0;
                e->count = h.runs;
            }
        }
        if (k == length - 1) {
            sc_ballgame_event *e = push(out, SC_BALLGAME_END, h.inning, h.half);
            e->errors = g->errors_this_half;
            g->half_index += 1;
            g->ticks_into_half = 0;
            if (g->half_index == g->half_count) {
                g->over = true;
                sc_ballgame_event *f = push(out, SC_BALLGAME_FINAL, 0, 0);
                f->away = g->away_score;
                f->home = g->home_score;
            }
        } else {
            g->ticks_into_half += 1;
        }
    }
    g->tick += 1;
    out->tick = t;
    out->half_index = g->half_index;
    out->ticks_into_half = g->ticks_into_half;
    sc_ballgame_current(g, &out->inning, &out->half);
    out->away_score = g->away_score;
    out->home_score = g->home_score;
    out->over = g->over;
}

void sc_ballgame_digest_mix(sc_digest *d, const sc_ballgame_snapshot *s) {
    sc_digest_mix(d, s->tick);
    sc_digest_mix(d, s->half_index);
    sc_digest_mix(d, s->ticks_into_half);
    sc_digest_mix(d, s->inning);
    sc_digest_mix(d, s->half);
    sc_digest_mix(d, s->away_score);
    sc_digest_mix(d, s->home_score);
    sc_digest_mix_bool(d, s->over);
    sc_digest_mix(d, s->event_count);
    for (int i = 0; i < s->event_count; i++) {
        const sc_ballgame_event *e = &s->events[i];
        switch (e->kind) {
            case SC_BALLGAME_START:
                sc_digest_mix(d, 0);
                sc_digest_mix(d, e->inning);
                sc_digest_mix(d, e->half);
                break;
            case SC_BALLGAME_ERROR:
                sc_digest_mix(d, 1);
                sc_digest_mix(d, e->index);
                sc_digest_mix(d, e->inning);
                sc_digest_mix(d, e->half);
                sc_digest_mix_bool(d, e->charged_to_home);
                sc_digest_mix_bool(d, e->run_scored);
                break;
            case SC_BALLGAME_RUNS:
                sc_digest_mix(d, 2);
                sc_digest_mix(d, e->team);
                sc_digest_mix(d, e->count);
                sc_digest_mix(d, e->inning);
                sc_digest_mix(d, e->half);
                break;
            case SC_BALLGAME_FINAL:
                sc_digest_mix(d, 3);
                sc_digest_mix(d, e->away);
                sc_digest_mix(d, e->home);
                break;
            case SC_BALLGAME_END:
                sc_digest_mix(d, 5);
                sc_digest_mix(d, e->inning);
                sc_digest_mix(d, e->half);
                sc_digest_mix(d, e->errors);
                break;
        }
    }
}

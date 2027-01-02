/*
 * A turn of the game (see story.h).
 */
#include "story.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"
#include "orders.h"
#include "script.h"
#include "snow_nose_pas.h"                     /* SNOWNOSE.PAS and STORY.PAS, letter by letter: the build writes these two */
#include "story_pas.h"

/* ---- what can be told. STORY.PAS has these names without the TELLS_, and the numbers go into the log: a new one comes last. ---- */

#define TEXTS(X) \
	X(TELLS_BEGINS) X(TELLS_AT_ISLAND) X(TELLS_AT_NORTH_OF_ISLAND) X(TELLS_AT_WEST_OF_ISLAND) \
	X(TELLS_AT_EAST_OF_ISLAND) X(TELLS_AT_WEST_BANK) X(TELLS_AT_NORTH_BANK) X(TELLS_AT_EAST_BANK) \
	X(TELLS_TOY_HERE) X(TELLS_TOY_BELOW) X(TELLS_STANDS_ON_TOY) X(TELLS_IS_MARKED) X(TELLS_WEST_IS_MARKED) \
	X(TELLS_EAST_IS_MARKED) X(TELLS_SHAKES) X(TELLS_DRIFTS) X(TELLS_TOO_HIGH) X(TELLS_NO_WAY) X(TELLS_SHUT) \
	X(TELLS_TAKEN) X(TELLS_HAS_IT) X(TELLS_NOT_HERE) X(TELLS_CARRIES_TOY) X(TELLS_CARRIES_NOTHING) \
	X(TELLS_TIME_PASSES) X(TELLS_MARKED) X(TELLS_WHICH_PLANT) X(TELLS_GOES_IN) X(TELLS_VISITOR_COMES) \
	X(TELLS_NOBODY_COMES) X(TELLS_NO_ANSWER) X(TELLS_OVER)

static const char *const text_names[] = {
#define X(name) &#name[6],
	TEXTS(X)
#undef X
};
static const local_phrase texts[] = {
#define X(name) { TEXT_##name },
	TEXTS(X)
#undef X
};
enum { TEXT_COUNT = sizeof texts / sizeof *texts };

const char *snow_nose_text(int64_t which) { return which < 0 || which >= TEXT_COUNT ? NULL : local_of(texts[which]); }
const char *snow_nose_exception(int64_t which) { return which <= 0 || which >= RAISED_KINDS ? "" : engine_exception_name((engine_exception)which); }

enum { UNNAMED, WEST_PLANT, EAST_PLANT, ISLAND_PLANT };                /* as the table has them, by their ids */
enum { COMMANDS = SNOW_NOSE_TELLS - SNOW_NOSE_START, PLACES = SNOW_NOSE_PLAYER_INSIDE + 1 };

static demandada_program *story;

/* ---- between the tables and the rules ---- */

enum { LEVEL = 16, FIRST_X = 1, LAST_X = SN_WIDE - 2, FIRST_Y = 1, LAST_Y = SN_HIGH - 2 };     /* the cells within the walls */

static int within(int64_t v, int low, int high) { return v < low ? low : v > high ? high : (int)v; }

/* He stands on it, if it lies there: it is a level high, and as wide as he is. */
static bool on_toy(const sn_rest *r) { return !r->aboard && r->z == LEVEL && abs(r->x - r->toy_x) < 15 && abs(r->y - r->toy_y) < 15; }

/* The tables can be changed by whoever has the file, so what they say is brought to where somebody can be. */
static sn_rest rest_of(const snow_nose_world *w)
{
	const snow_nose_player *p = w->player;
	const snow_nose_toy *t = w->toy;
	sn_rest r = { .z = LEVEL, .aboard = 1 };
	if (w->nplayer) {
		r.x = 16 * within(p->x, FIRST_X, LAST_X) + within(p->across, 0, 15);
		r.y = 16 * within(p->y, FIRST_Y, LAST_Y) + within(p->down, 0, 15);
		r.z = (int)p->height;
		r.face = within(p->face, SN_NE, SN_NW);
		r.wet = p->wet != 0;
	}
	if (w->ntoy && t->state == SNOW_NOSE_TOY_AFLOAT) {
		r.aboard = 0;
		r.toy_x = 16 * within(t->x, FIRST_X, LAST_X) + within(t->across, 0, 15);
		r.toy_y = 16 * within(t->y, FIRST_Y, LAST_Y) + within(t->down, 0, 15);
	}
	for (int64_t i = 0; i < w->nplant && i < SN_PLANTS; i++) if (w->plant[i].state == SNOW_NOSE_PLANT_MARKED) r.marks |= 1 << i;
	if (!on_toy(&r)) r.z = sn_floor_at(&sn_island, r.x >> 4, r.y >> 4);
	return r;
}

/* Which of the places it is: on a height of two levels a bank, and else the island, or the water on one side of it */
static int place_at(int x, int y, int z)
{
	const int cx = x >> 4, cy = y >> 4;
	if (z > LEVEL) return cy < 4 ? SNOW_NOSE_PLAYER_NORTH_BANK : cx < 4 ? SNOW_NOSE_PLAYER_WEST_BANK : SNOW_NOSE_PLAYER_EAST_BANK;
	if (sn_floor_at(&sn_island, cx, cy) == LEVEL) return SNOW_NOSE_PLAYER_ISLAND;
	return cx < 8 ? SNOW_NOSE_PLAYER_WEST_OF_ISLAND : cx > 12 ? SNOW_NOSE_PLAYER_EAST_OF_ISLAND : SNOW_NOSE_PLAYER_NORTH_OF_ISLAND;
}

/* The cell of a place that he goes to.  Onto a bank it is beside him, and on the island on his side. */
static sn_order way_to(int64_t place, const sn_rest *r)
{
	const int cx = r->x >> 4, cy = r->y >> 4;
	sn_order order = { SN_GO, cx, cy, 0 };
	switch (place) {
	case SNOW_NOSE_PLAYER_ISLAND:          order.cx = cx > 12 ? 11 : 9; order.cy = 15; break;
	case SNOW_NOSE_PLAYER_NORTH_OF_ISLAND: order.cx = 10; order.cy = 11; break;
	case SNOW_NOSE_PLAYER_WEST_OF_ISLAND:  order.cx = 6; order.cy = 15; break;
	case SNOW_NOSE_PLAYER_EAST_OF_ISLAND:  order.cx = 14; order.cy = 15; break;
	case SNOW_NOSE_PLAYER_WEST_BANK:       order.cx = 2; order.cy = cy < 4 ? 10 : cy; break;
	case SNOW_NOSE_PLAYER_NORTH_BANK:      order.cx = 10; order.cy = 2; break;
	case SNOW_NOSE_PLAYER_EAST_BANK:       order.cx = 18; order.cy = 13; break;
	default: order.what = SN_NOTHING;
	}
	return order;
}

typedef struct {
	snow_nose_world *w;
	const slop_event *event;
	slop_out *out;
	sn_rest rest;                                      /* where he stands at the moment, as the tables have it */
} turn;

/* A row gets to a state, unless it is there. */
static void become(turn *t, int64_t *state, int64_t to, int kinds, int64_t id, bool *changed)
{
	if (*state == to) return;
	*state = to;
	*changed = true;
	slop_became(t->out, kinds + (int)to, id);
}

/* What the rules have come to goes into the tables. */
static void keep(turn *t, const sn_game *g)
{
	snow_nose_world *w = t->w;
	const bool inside = g->s.called;
	sn_rest *r = &t->rest;
	sn_at_rest(g, r);
	for (int64_t i = 0; i < w->nplant && i < SN_PLANTS; i++)
		if (r->marks & 1 << i) become(t, &w->plant[i].state, SNOW_NOSE_PLANT_MARKED, SNOW_NOSE_BECAME_PLANT, w->plant[i].id, &w->plant_changed);
	if (w->ntoy) {
		snow_nose_toy *toy = w->toy;
		const int x = r->aboard ? r->x : r->toy_x, y = r->aboard ? r->y : r->toy_y;
		toy->x = x >> 4;
		toy->y = y >> 4;
		toy->across = x & 15;
		toy->down = y & 15;
		w->toy_changed = true;
		become(t, &toy->state, r->aboard ? SNOW_NOSE_TOY_ABOARD : SNOW_NOSE_TOY_AFLOAT, SNOW_NOSE_BECAME_TOY, toy->id, &w->toy_changed);
	}
	if (inside && w->ndoor) become(t, &w->door->state, SNOW_NOSE_DOOR_OPEN, SNOW_NOSE_BECAME_DOOR, w->door->id, &w->door_changed);
	if (w->nplayer) {
		snow_nose_player *p = w->player;
		p->x = r->x >> 4;
		p->y = r->y >> 4;
		p->across = r->x & 15;
		p->down = r->y & 15;
		p->height = r->z;
		p->face = r->face;
		p->wet = r->wet;
		w->player_changed = true;
		become(t, &p->state, inside ? SNOW_NOSE_PLAYER_INSIDE : place_at(r->x, r->y, r->z), SNOW_NOSE_BECAME_PLAYER, p->id, &w->player_changed);
	}
	if (inside && w->nvisitor && g->s.followed) {
		w->visitor->x = sn_island.door_x1;
		w->visitor->y = sn_island.door_y + 1;
		become(t, &w->visitor->state, SNOW_NOSE_VISITOR_THERE, SNOW_NOSE_BECAME_VISITOR, w->visitor->id, &w->visitor_changed);
	}
}

/* ---- what a story can ask, and do: STORY.PAS says what each of these is for ---- */

#define ASKS(name, answer) \
	static int64_t name(void *context, demandada_script *s, const int64_t *given) { const turn *t = context; (void)s; (void)given; return answer; }

static bool marked(const turn *t, int plant) { return t->rest.marks & 1 << (plant - 1); }
static int64_t where(const turn *t) { return t->w->nplayer ? t->w->player->state : SNOW_NOSE_PLAYER_ISLAND; }

ASKS (command,             t->event->kind - SNOW_NOSE_START)
ASKS (plant,               t->event->entity < UNNAMED || t->event->entity > ISLAND_PLANT ? UNNAMED : t->event->entity)
ASKS (place,               where(t))
ASKS (toy_place,           t->rest.aboard ? where(t) : place_at(t->rest.toy_x, t->rest.toy_y, 0))
ASKS (has_toy,             t->rest.aboard)
ASKS (stands,              on_toy(&t->rest))
ASKS (west_plant_marked,   marked(t, WEST_PLANT))
ASKS (east_plant_marked,   marked(t, EAST_PLANT))
ASKS (island_plant_marked, marked(t, ISLAND_PLANT))
ASKS (visited,             t->w->nvisitor && t->w->visitor->state == SNOW_NOSE_VISITOR_THERE)

static int64_t tell(void *context, demandada_script *s, const int64_t *given)
{
	(void)s;
	slop_emit(((turn *)context)->out, SNOW_NOSE_TELLS, 0, given[0], 0);
	return 0;
}

/* An order, or so many frames without one, in a game that begins as the tables have it. What comes of it goes back there. */
static int64_t play(turn *t, demandada_script *s, sn_order order, int frames)
{
	sn_game *g = malloc(sizeof *g);
	if (!g || !sn_start_at(g, &sn_island, &t->rest)) {
		free(g);
		demandada_fail(s);
		return 0;
	}
	if (frames) sn_let_be(g, frames);
	else if (order.what != SN_NOTHING && (order.what != SN_MARK || order.plant)) sn_do(g, order);
	keep(t, g);
	sn_end(g);
	free(g);
	return 0;
}

/* The plants have other numbers in the room's own list. */
static int in_room(int64_t plant)
{
	for (int i = 0; i < SN_PLANTS; i++) if (plant > UNNAMED && sn_island.plants[i].bit == 1 << (plant - 1)) return i + 1;
	return 0;
}

static int64_t go(void *t, demandada_script *s, const int64_t *given) { return play(t, s, way_to(given[0], &((turn *)t)->rest), 0); }
static int64_t take_toy(void *t, demandada_script *s, const int64_t *given) { (void)given; return play(t, s, (sn_order){ SN_FETCH, 0, 0, 0 }, 0); }
static int64_t stand_on_toy(void *t, demandada_script *s, const int64_t *given) { (void)given; return play(t, s, (sn_order){ SN_ONTO, 0, 0, 0 }, 0); }
static int64_t mark_plant(void *t, demandada_script *s, const int64_t *given) { return play(t, s, (sn_order){ SN_MARK, 0, 0, in_room(given[0]) }, 0); }
static int64_t call_at_door(void *t, demandada_script *s, const int64_t *given) { (void)given; return play(t, s, (sn_order){ SN_CALL, 0, 0, 0 }, 0); }
static int64_t let_pass(void *t, demandada_script *s, const int64_t *given) { return play(t, s, (sn_order){ SN_NOTHING, 0, 0, 0 }, given[0] > 3600 ? 3600 : (int)given[0]); }

static const demandada_thing things[] = {
	{ "command", command }, { "plant", plant }, { "place", place }, { "toy_place", toy_place }, { "has_toy", has_toy }, { "on_toy", stands },
	{ "west_plant_marked", west_plant_marked }, { "east_plant_marked", east_plant_marked }, { "island_plant_marked", island_plant_marked }, { "visited", visited },
	{ "tell", tell }, { "go", go }, { "take_toy", take_toy }, { "stand_on_toy", stand_on_toy }, { "mark_plant", mark_plant }, { "call_at_door", call_at_door },
	{ "let_pass", let_pass }, { NULL, NULL },
};

/* A story has everything that it needs, so it never waits. So many cards are enough for it, and what isn't over then would never be. */
enum { CARDS_IN_A_TURN = 100000 };

void snow_nose_turn(void *world, const slop_event *event, slop_out *out)
{
	turn t = { .w = world, .event = event, .out = out };
	demandada_script *s;
	if (event->kind < SNOW_NOSE_START || event->kind >= SNOW_NOSE_TELLS || !story) return;
	t.rest = rest_of(t.w);
	s = demandada_script_new(story, &t);
	if (!s) slop_emit(out, SNOW_NOSE_STOPS, 0, RAISED_STORAGE_ERROR, 0);
	else if (demandada_turn(s, CARDS_IN_A_TURN) != DEMANDADA_OVER) {
		const engine_exception raised = demandada_script_raised(s);
		slop_emit(out, SNOW_NOSE_STOPS, 0, raised ? raised : RAISED_STORAGE_ERROR, demandada_script_place(s).line);
	}
	demandada_script_free(s);
}

/* ---- the story ---- */

const char *snow_nose_cards(void) { return story ? demandada_program_cards(story) : ""; }

/* The commands are the inputs of the description, and the places the states of the player. Whether the unit has the same is asked here. */
static bool has_lists(const demandada_program *p)
{
	static const char *const plants[] = { "unnamed", "west_plant", "east_plant", "island_plant" };
	const char *commands[COMMANDS];
	const slop_table *player = snow_nose_game.tables;
	for (int i = 0; i < COMMANDS; i++) commands[i] = snow_nose_game.kinds[SNOW_NOSE_START + i].name;
	while (strcmp(player->name, "player")) player++;
	const slop_column *state = &player->columns[player->state];
	return state->nstates == PLACES && demandada_program_lists(p, "commands", commands, COMMANDS) && demandada_program_lists(p, "places", state->states, PLACES) &&
	       demandada_program_lists(p, "plants", plants, 4) && demandada_program_lists(p, "texts", text_names, TEXT_COUNT);
}

bool snow_nose_told(slop_game *game, const char *program, char *wrong, size_t size)
{
	static const demandada_world world = { .name = "story", .unit = story_pas, .things = things };
	static char machines[80];
	demandada_complaint complaint;
	demandada_program_free(story);
	story = demandada_program_new("the story", program ? program : snow_nose_pas, &world, &complaint);
	if (!story) {
		snprintf(wrong, size, "%d:%d: %s", complaint.at.line, complaint.at.column, complaint.words);
		return false;
	}
	if (!has_lists(story)) {
		snprintf(wrong, size, " the unit Story has other lists than the game");
		return false;
	}
	/* Which machines a file was played with is the description's, the rules', and the story's. */
	snprintf(machines, sizeof machines, "%s, rules 3, story %016" PRIx64, snow_nose_game.machines, demandada_program_number(story));
	*game = snow_nose_game;
	game->machines = machines;
	return true;
}

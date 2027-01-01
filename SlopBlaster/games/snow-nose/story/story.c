/*
 * A turn of the game (see story.h).
 */
#include "story.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"
#include "local.h"
#include "orders.h"
#include "snow_nose_story.h"                   /* snow_nose.adb, letter by letter: the build writes that */
#include "translator.h"

/* ---- what can be told. Ada has these names without the TELLS_, and the numbers go into the log: a new one comes last. ---- */

#define TEXTS(X) \
	X(TELLS_BEGINS) X(TELLS_ISLAND) X(TELLS_NORTH_OF_ISLAND) X(TELLS_WEST_OF_ISLAND) X(TELLS_EAST_OF_ISLAND) X(TELLS_WEST_BANK) \
	X(TELLS_NORTH_BANK) X(TELLS_EAST_BANK) X(TELLS_TOY_HERE) X(TELLS_TOY_BELOW) X(TELLS_STANDS_ON_TOY) X(TELLS_IS_MARKED) \
	X(TELLS_WEST_IS_MARKED) X(TELLS_EAST_IS_MARKED) X(TELLS_SHAKES) X(TELLS_DRIFTS) X(TELLS_TOO_HIGH) X(TELLS_NO_WAY) X(TELLS_SHUT) \
	X(TELLS_TAKEN) X(TELLS_HAS_IT) X(TELLS_NOT_HERE) X(TELLS_CARRIES_TOY) X(TELLS_CARRIES_NOTHING) \
	X(TELLS_TIME_PASSES) X(TELLS_MARKED) X(TELLS_WHICH_PLANT) X(TELLS_GOES_IN) X(TELLS_VISITOR_COMES) X(TELLS_NOBODY_COMES) \
	X(TELLS_NO_ANSWER) X(TELLS_OVER)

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

/* ---- package Story: story.ads says what each of these is for ---- */

enum { A_COMMAND, A_PLANT, A_PLACE, A_TOY_PLACE, HAS_TOY, ON_TOY, WEST_MARKED, EAST_MARKED, ISLAND_MARKED, VISITED };
enum { TELLS, GOES, TAKES, STANDS, MARKS, CALLS, WAITS };
enum { UNNAMED, WEST_PLANT, EAST_PLANT, ISLAND_PLANT };                /* as the table has them, by their ids */
enum { COMMANDS = SNOW_NOSE_TELLS - SNOW_NOSE_START, PLACES = SNOW_NOSE_PLAYER_INSIDE + 1 };

static const char *const plant_names[] = { "Unnamed", "West_Plant", "East_Plant", "Island_Plant" };
static const char *command_names[COMMANDS];
static ada_list lists[] = {
	{ "Commands", command_names, COMMANDS }, { "Plants", plant_names, 4 }, { "Places", NULL, PLACES }, { "Texts", text_names, TEXT_COUNT },
};
static const ada_thing things[] = {
	{ "Command", true, "Commands", NULL, A_COMMAND }, { "Plant", true, "Plants", NULL, A_PLANT }, { "Place", true, "Places", NULL, A_PLACE },
	{ "Toy_Place", true, "Places", NULL, A_TOY_PLACE }, { "Has_Toy", true, "Boolean", NULL, HAS_TOY }, { "On_Toy", true, "Boolean", NULL, ON_TOY },
	{ "West_Plant_Marked", true, "Boolean", NULL, WEST_MARKED }, { "East_Plant_Marked", true, "Boolean", NULL, EAST_MARKED },
	{ "Island_Plant_Marked", true, "Boolean", NULL, ISLAND_MARKED }, { "Visited", true, "Boolean", NULL, VISITED },
	{ "Tell", false, "Texts", "What", TELLS }, { "Go", false, "Places", "To", GOES }, { "Take", false, NULL, NULL, TAKES },
	{ "Stand", false, NULL, NULL, STANDS }, { "Mark", false, "Plants", "The", MARKS }, { "Call", false, NULL, NULL, CALLS },
	{ "Wait", false, "Natural", "Ticks", WAITS },
};
static const ada_package package = { "Story", lists, 4, things, sizeof things / sizeof *things };

static engine_program *story;
static ada_translation *translation;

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

/* ---- what the story asks, and what it says ---- */

static bool marked(const turn *t, int plant) { return t->rest.marks & 1 << (plant - 1); }

static engine_exception ask(void *context, int64_t which, int64_t *answer)
{
	const turn *t = context;
	const snow_nose_world *w = t->w;
	const sn_rest *r = &t->rest;
	switch (which) {
	case A_COMMAND:   *answer = t->event->kind - SNOW_NOSE_START; break;
	case A_PLANT:     *answer = t->event->entity < UNNAMED || t->event->entity > ISLAND_PLANT ? UNNAMED : t->event->entity; break;
	case A_PLACE:     *answer = w->nplayer ? w->player->state : SNOW_NOSE_PLAYER_ISLAND; break;
	case A_TOY_PLACE: *answer = r->aboard ? w->player->state : place_at(r->toy_x, r->toy_y, 0); break;
	case HAS_TOY:     *answer = r->aboard; break;
	case ON_TOY:      *answer = on_toy(r); break;
	case WEST_MARKED: case EAST_MARKED: case ISLAND_MARKED: *answer = marked(t, (int)which - WEST_MARKED + WEST_PLANT); break;
	case VISITED:     *answer = w->nvisitor && w->visitor->state == SNOW_NOSE_VISITOR_THERE; break;
	default: return RAISED_PROGRAM_ERROR;
	}
	return RAISED_NOTHING;
}

/* The plants have other numbers in the room's own list. */
static int in_room(int64_t plant)
{
	for (int i = 0; i < SN_PLANTS; i++) if (plant > UNNAMED && sn_island.plants[i].bit == 1 << (plant - 1)) return i + 1;
	return 0;
}

static engine_exception tell(void *context, int64_t which, int64_t what)
{
	turn *t = context;
	sn_order order = { SN_NOTHING, 0, 0, 0 };
	sn_game *g;
	switch (which) {
	case TELLS:  slop_emit(t->out, SNOW_NOSE_TELLS, 0, what, 0); return RAISED_NOTHING;
	case GOES:   order = way_to(what, &t->rest); break;
	case TAKES:  order.what = SN_FETCH; break;
	case STANDS: order.what = SN_ONTO; break;
	case MARKS:  order.what = SN_MARK; order.plant = in_room(what); break;
	case CALLS:  order.what = SN_CALL; break;
	case WAITS:  break;
	default: return RAISED_PROGRAM_ERROR;
	}
	g = malloc(sizeof *g);
	if (!g || !sn_start_at(g, &sn_island, &t->rest)) {
		free(g);
		return RAISED_STORAGE_ERROR;
	}
	if (which == WAITS) sn_let_be(g, what > 3600 ? 3600 : (int)what);
	else if (order.what != SN_NOTHING && (order.what != SN_MARK || order.plant)) sn_do(g, order);
	keep(t, g);
	sn_end(g);
	free(g);
	return RAISED_NOTHING;
}

static void put(void *context, const char *text) { (void)context; (void)text; }       /* a story tells by numbers */

void snow_nose_turn(void *world, const slop_event *event, slop_out *out)
{
	turn t = { .w = world, .event = event, .out = out };
	const engine_game game = { .put = put, .ask = ask, .tell = tell, .context = &t };
	engine e;
	if (event->kind < SNOW_NOSE_START || event->kind >= SNOW_NOSE_TELLS || !story) return;
	t.rest = rest_of(t.w);
	if (!engine_start(&e, story, &game, &engine_usual)) {
		slop_emit(out, SNOW_NOSE_STOPS, 0, RAISED_STORAGE_ERROR, 0);
		return;
	}
	while (engine_step(&e) == ENGINE_RUNS) { }
	if (e.state != ENGINE_DONE) {
		const int at = story->subprograms->cards[e.now.next].line - 1;         /* of the cards, and so of the program in Ada */
		slop_emit(out, SNOW_NOSE_STOPS, 0, e.state == ENGINE_RAISED ? (int64_t)e.raised : RAISED_STORAGE_ERROR, translation->lines[at].at.line);
	}
	engine_stop(&e);
}

/* ---- the story ---- */

/* The states of the player are the places, and the inputs are the commands: both as the description has them. */
static bool take_names(void)
{
	for (int i = 0; i < COMMANDS; i++) command_names[i] = snow_nose_game.kinds[SNOW_NOSE_START + i].name;
	for (int i = 0; i < snow_nose_game.ntables; i++) {
		const slop_table *table = &snow_nose_game.tables[i];
		if (strcmp(table->name, "player")) continue;
		lists[2].values = table->columns[table->state].states;
		return table->columns[table->state].nstates == PLACES;
	}
	return false;
}

const char *snow_nose_cards(void) { return translation ? translation->cards : ""; }

void snow_nose_package(FILE *to)
{
	take_names();
	fprintf(to, "package %s is\n", package.name);
	for (int i = 0; i < package.list_count; i++) {
		fprintf(to, "   type %s is (", lists[i].name);
		for (int n = 0; n < lists[i].count; n++) fprintf(to, "%s%s", n ? ", " : "", lists[i].values[n]);
		fprintf(to, ");\n");
	}
	for (int i = 0; i < package.thing_count; i++) {
		const ada_thing *thing = &things[i];
		if (thing->asks) fprintf(to, "   function %s return %s;\n", thing->name, thing->type);
		else if (thing->type) fprintf(to, "   procedure %s (%s : %s);\n", thing->name, thing->takes, thing->type);
		else fprintf(to, "   procedure %s;\n", thing->name);
	}
	fprintf(to, "end %s;\n", package.name);
}

bool snow_nose_told(slop_game *game, const char *ada, char *wrong, size_t size)
{
	static char machines[80];
	ada_complaint complaint;
	engine_complaint refused;
	uint64_t h = 14695981039346656037ull;
	char *cards;
	int n;
	if (!take_names()) {
		snprintf(wrong, size, "the description has other places than the story");
		return false;
	}
	engine_free(story);
	ada_translation_free(translation);
	story = NULL;
	translation = ada_translate_for(&package, ada ? ada : (const char *)snow_nose_story, &complaint);
	if (!translation) {
		snprintf(wrong, size, "%d:%d: %s", complaint.at.line, complaint.at.column, complaint.words);
		return false;
	}
	story = engine_read(translation->cards, &refused);
	if (!story) {
		snprintf(wrong, size, "the cards of the story don't fit, in line %d: %s", refused.line, refused.words);
		return false;
	}
	/* Which machines a file was played with is the description's, the rules', and the story's: FNV-1a over its cards, without
	 * what is written beside them. */
	n = engine_write(story, NULL, 0) + 1;
	cards = malloc((size_t)n);
	if (!cards) {
		snprintf(wrong, size, "there is no memory for the story");
		return false;
	}
	engine_write(story, cards, (size_t)n);
	for (const char *c = cards; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull;
	free(cards);
	snprintf(machines, sizeof machines, "%s, rules 3, story %016" PRIx64, snow_nose_game.machines, h);
	*game = snow_nose_game;
	game->machines = machines;
	return true;
}

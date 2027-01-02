/*
 * Scripts inside another program (see script.h).
 */
#include "script.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_GIVEN = 32, PAGE = 256 };

/* On a PC a card takes time and no steam, and nobody here captures anything. */
static const engine_limits limits = { .steam = LONG_MAX, .heap = 1, .calls = 200 };

struct demandada_program {
	const demandada_world *world;
	demandada_translation *translation;
	engine_program *cards;
};

struct demandada_script {
	const demandada_program *program;
	void *context;
	engine e;
	int64_t given[MOST_GIVEN];     /* to what is asked next */
	int64_t sleeps;                /* so many turns from now on */
	bool waits, failed;
	uint64_t until;                /* what the clock of its PC says at the end of this turn */
};

/* ---- what the game does ---- */

static engine_exception tell(void *context, int64_t which, int64_t what)
{
	demandada_script *s = context;
	if (which >= MOST_GIVEN) return RAISED_PROGRAM_ERROR;
	s->given[which] = what;
	return RAISED_NOTHING;
}

static engine_exception ask(void *context, int64_t which, int64_t *answer)
{
	demandada_script *s = context;
	*answer = s->program->world->things[which].does(s->context, s, s->given);
	return s->failed ? RAISED_STORAGE_ERROR : RAISED_NOTHING;
}

void demandada_fail(demandada_script *s) { s->failed = true; }

static void writes(void *context, char letter)
{
	demandada_script *s = context;
	if (s->program->world->writes) s->program->world->writes(s->context, letter);
}

static void put(void *context, const char *text) { for (; *text; text++) writes(context, *text); }

/* The clock of its PC goes to the end of the turn, and that ends it after this card. */
void demandada_sleep(demandada_script *s, int64_t turns)
{
	if (turns < 1) return;
	s->waits = true;
	s->sleeps = turns - 1;
	s->e.pc->clock = s->until;
}

int64_t demandada_wait(void *context, demandada_script *s, const int64_t *given)
{
	(void)context;
	demandada_sleep(s, given[0]);
	return 0;
}

/* ---- its store ---- */

uint8_t *demandada_bytes(demandada_script *s, int64_t address, size_t size)
{
	const uint32_t at = pc_place((uint32_t)address);
	return at + size <= PC_STORE ? s->e.pc->store + at : NULL;
}

const char *demandada_text(demandada_script *s, int64_t address, char text[256])
{
	const uint8_t *from = demandada_bytes(s, address, 256);
	const size_t n = from ? *from : 0;
	if (n) memcpy(text, from + 1, n);
	text[n] = 0;
	return text;
}

void demandada_put_text(demandada_script *s, int64_t address, const char *text, int most)
{
	const size_t room = most < 255 ? (size_t)most : 255, n = strlen(text) < room ? strlen(text) : room;
	uint8_t *to = demandada_bytes(s, address, n + 1);
	if (!to) return;
	*to = (uint8_t)n;
	memcpy(to + 1, text, n);
}

/* ---- programs ---- */

static const char *find(void *context, const char *name)
{
	const demandada_world *world = context;
	return strcmp(name, world->name) ? demandada_unit(name) : world->unit;
}

static int outside(void *context, const char *library, const char *name)
{
	const demandada_world *world = context;
	if (strcmp(library, world->name)) return -1;
	for (int i = 0; world->things[i].name; i++) if (!strcmp(name, world->things[i].name)) return i;
	return -1;
}

demandada_program *demandada_program_new(const char *name, const char *source, const demandada_world *world, demandada_complaint *wrong)
{
	const demandada_library library = { .find = find, .outside = outside, .context = (void *)world };
	demandada_program *p = calloc(1, sizeof *p);
	engine_complaint refused = { 0 };
	*wrong = (demandada_complaint){ .words = "There isn't enough memory." };
	if (!p) return NULL;
	p->world = world;
	p->translation = demandada_translate(name, source, &library, wrong);
	p->cards = p->translation ? engine_read(p->translation->cards, &refused) : NULL;
	if (p->cards) return p;
	if (p->translation) memcpy(wrong->words, refused.words, sizeof wrong->words - 1);         /* That is a mistake of the translator. */
	demandada_program_free(p);
	return NULL;
}

void demandada_program_free(demandada_program *p)
{
	if (!p) return;
	engine_free(p->cards);
	demandada_translation_free(p->translation);
	free(p);
}

bool demandada_program_lists(const demandada_program *p, const char *list, const char *const *names, int count)
{
	for (int i = 0; i < count; i++) {
		const char *a = demandada_listed(p->translation, p->world->name, list, i), *b = names[i];
		while (a && *a && *a == tolower((unsigned char)*b)) a++, b++;
		if (!a || *a || *b) return false;
	}
	return !demandada_listed(p->translation, p->world->name, list, count);
}

const char *demandada_program_cards(const demandada_program *p) { return p->translation->cards; }

/* FNV-1a, by G. Fowler, L. C. Noll and K.-P. Vo */
static uint64_t count_in(uint64_t number, const void *bytes, size_t size)
{
	for (const uint8_t *b = bytes; size--; b++) number = (number ^ *b) * 1099511628211u;
	return number;
}

uint64_t demandada_program_number(const demandada_program *p)
{
	const int size = engine_write(p->cards, NULL, 0);
	char *cards = malloc((size_t)size + 1);
	uint64_t number = 14695981039346656037u;
	if (!cards) return 0;
	engine_write(p->cards, cards, (size_t)size + 1);
	number = count_in(number, cards, (size_t)size);
	number = count_in(number, p->translation->data, (size_t)p->translation->data_size);
	number = count_in(number, p->translation->texts, (size_t)p->translation->text_size);
	free(cards);
	return number;
}

/* ---- scripts ---- */

demandada_script *demandada_script_new(const demandada_program *p, void *context)
{
	demandada_script *s = calloc(1, sizeof *s);
	if (!s) return NULL;
	const engine_game game = { .ask = ask, .tell = tell, .put = put, .context = s };
	s->program = p;
	s->context = context;
	if (!engine_start(&s->e, p->cards, &game, &limits) || !(s->e.pc = pc_new(0))) { demandada_script_free(s); return NULL; }
	demandada_prepare(p->translation, s->e.pc);
	s->e.pc->writes = writes;
	s->e.pc->writes_to = s;
	return s;
}

void demandada_script_free(demandada_script *s)
{
	if (!s) return;
	if (s->e.pc) pc_free(s->e.pc);
	engine_stop(&s->e);
	free(s);
}

static demandada_state state_of(const demandada_script *s)
{
	return s->e.state == ENGINE_RAISED ? DEMANDADA_RAISED : s->e.state != ENGINE_RUNS ? DEMANDADA_OVER : s->waits ? DEMANDADA_WAITS : DEMANDADA_BUSY;
}

demandada_state demandada_turn(demandada_script *s, long cards)
{
	if (s->e.state != ENGINE_RUNS) return state_of(s);
	if (s->sleeps) { s->sleeps--; return DEMANDADA_WAITS; }
	s->waits = false;
	s->until = s->e.pc->clock + (uint64_t)cards * PC_CARD_TAKES;
	engine_run(&s->e, s->until);
	return state_of(s);
}

engine_exception demandada_script_raised(const demandada_script *s) { return s->e.state == ENGINE_RAISED ? s->e.raised : RAISED_NOTHING; }

static demandada_place place_of(const demandada_script *s, const engine_frame *frame, int card)
{
	const engine_subprogram *is = &s->program->cards->subprograms[frame->which];
	return card < is->count ? s->program->translation->lines[is->cards[card].line - 1] : (demandada_place){ 0 };
}

demandada_place demandada_script_place(const demandada_script *s)
{
	demandada_place at = place_of(s, &s->e.now, s->e.now.next);
	for (int i = s->e.depth; at.file && i-- > 0; ) at = place_of(s, &s->e.callers[i], s->e.callers[i].next - 1);
	return at;
}

/* ---- to go back to ---- */

/* First what has no other size, then the stacks, and then each page of the store that isn't empty, with its address before it */
typedef struct { demandada_script script; pc pc; int height, pages; } kept;

static bool is_empty(const uint8_t *page)
{
	static const uint8_t nothing[PAGE];
	return !memcmp(page, nothing, PAGE);
}

static void more(char *to, size_t room, size_t *at, const void *what, size_t size)
{
	if (size && *at + size <= room) memcpy(to + *at, what, size);
	*at += size;
}

size_t demandada_script_keep(const demandada_script *s, void *to, size_t room)
{
	const engine *e = &s->e;
	kept k = { .script = *s, .pc = *e->pc, .height = e->now.base + e->now.height };
	size_t at = 0;
	for (uint32_t i = 0; i < PC_STORE; i += PAGE) k.pages += !is_empty(e->pc->store + i);
	more(to, room, &at, &k, sizeof k);
	more(to, room, &at, e->stack, sizeof *e->stack * (size_t)k.height);
	more(to, room, &at, e->callers, sizeof *e->callers * (size_t)e->depth);
	for (uint32_t i = 0; i < PC_STORE; i += PAGE) {
		if (is_empty(e->pc->store + i)) continue;
		more(to, room, &at, &i, sizeof i);
		more(to, room, &at, e->pc->store + i, PAGE);
	}
	return at;
}

static const char *take(const char *from, void *to, size_t size)
{
	if (size) memcpy(to, from, size);
	return from + size;
}

bool demandada_script_go_back(demandada_script *s, const void *from, size_t size)
{
	const demandada_script now = *s;
	const pc its = *s->e.pc;
	const char *p = from;
	kept k;
	if (size < sizeof k) return false;
	p = take(p, &k, sizeof k);
	const size_t stack = sizeof *now.e.stack * (size_t)k.height, callers = sizeof *now.e.callers * (size_t)k.script.e.depth;
	if (k.script.program != s->program || size != sizeof k + stack + callers + (size_t)k.pages * (sizeof(uint32_t) + PAGE)) return false;

	/* What was kept, but for where something is, as that is a matter of this script */
	*s = k.script;
	s->context = now.context;
	s->e.game = now.e.game;
	s->e.stack = now.e.stack;
	s->e.heap = now.e.heap;
	s->e.callers = now.e.callers;
	s->e.pc = now.e.pc;
	*s->e.pc = k.pc;
	s->e.pc->store = its.store;
	s->e.pc->writes = its.writes;
	s->e.pc->writes_to = its.writes_to;
	p = take(p, s->e.stack, stack);
	p = take(p, s->e.callers, callers);
	memset(its.store, 0, PC_STORE);
	for (int i = 0; i < k.pages; i++) {
		uint32_t at;
		p = take(p, &at, sizeof at);
		p = take(p, its.store + at, PAGE);
	}
	return true;
}

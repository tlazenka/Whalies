/*
 * The translator, last part: the cards, and the places among them (see parts.h).
 *
 * A card that nobody gets to is left out, as the machine doesn't take it. So at every card it is known how high the stack is there.
 */
#include "parts.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const struct { const char *written, *takes, *leaves; bool follows; } kinds[] = {
#define CARD(name, written, takes, leaves, follows) { written, takes, leaves, follows },
#include "cards.h"
#define CARD(name, written, takes, leaves, follows) { written, takes, leaves, follows },
#include "store.h"
};

static void *more_room(void *array, int count, int *room, size_t size)
{
	if (count < *room) return array;
	*room = *room * 2 + 256;
	array = realloc(array, size * (size_t)*room);
	if (!array) { fputs("There isn't enough memory for so many cards.\n", stderr); exit(2); }
	return array;
}

/* The next card. If nobody gets here, it is one that doesn't count. */
card *dd_put(translator *t, engine_kind kind)
{
	if (t->failed || !t->reached) return &t->none;
	t->cards = more_room(t->cards, t->card_count, &t->card_room, sizeof *t->cards);
	card *c = &t->cards[t->card_count++];
	*c = (card){ .kind = kind, .label = -1, .at = t->at };
	/* What a call leaves is for whoever calls, and what is there for RETURN for whoever checks that. */
	if (kind != CARD_CALL && kind != CARD_RETURN) t->height += (int)strlen(kinds[kind].leaves) - (int)strlen(kinds[kind].takes);
	t->reached = kinds[kind].follows;
	return c;
}

void dd_put_number(translator *t, engine_kind kind, int64_t n) { dd_put(t, kind)->first = n; }

void dd_put_truth(translator *t, bool truth)
{
	card *c = dd_put(t, CARD_LOAD_LITERAL);
	c->truth = true;
	c->first = truth;
}

void dd_put_range(translator *t, engine_kind kind, int64_t low, int64_t high)
{
	card *c = dd_put(t, kind);
	c->first = low;
	c->second = high;
}

void dd_instruct(translator *t, const char *format, ...)
{
	char text[200];
	va_list args;
	va_start(args, format);
	const int n = vsnprintf(text, sizeof text, format, args);
	va_end(args);
	char *kept = dd_keep(t, (size_t)n + 1);
	memcpy(kept, text, (size_t)n);
	dd_put(t, CARD_INSTRUCT)->text = kept;
}

/* ---- places ---- */

int dd_label(translator *t, const char *name)
{
	t->labels = more_room(t->labels, t->label_count, &t->label_room, sizeof *t->labels);
	t->labels[t->label_count] = (label){ .name = name, .line = t->at.line, .card = -1, .same = -1, .height = t->height };
	return t->label_count++;
}

static label *real(const translator *t, int which)
{
	while (t->labels[which].same >= 0) which = t->labels[which].same;
	return &t->labels[which];
}

/* A card that goes to a place, and brings there what is on the stack */
void dd_go(translator *t, engine_kind kind, int to)
{
	const bool reached = t->reached && !t->failed;
	dd_put(t, kind)->label = to;
	if (!reached) return;
	label *l = real(t, to);
	l->used = true;
	l->height = t->height;
}

/* This place is here. Who goes there comes together with whoever comes from above. */
void dd_place_label(translator *t, int which)
{
	label *l = real(t, which);
	l->card = t->card_count;
	if (t->failed || !l->used) return;
	t->reached = true;
	t->height = l->height;
}

int dd_both(translator *t, int a, int b)
{
	if (a < 0) return b;
	if (b < 0) return a;
	label *x = real(t, a), *y = real(t, b);
	if (x == y) return a;
	if (y->used) { x->used = true; x->height = y->height; }
	if (y->card >= 0) x->card = y->card;
	y->same = (int)(x - t->labels);
	return a;
}

/* ---- writing ---- */

/* A text that grows */
typedef struct { char *text; size_t size, room; } pile;

#if defined __GNUC__
__attribute__((format(printf, 2, 3)))
#endif
static int add(pile *p, const char *format, ...)
{
	va_list args;
	if (p->size + 1000 > p->room) {
		p->room = p->room * 2 + 65536;
		p->text = realloc(p->text, p->room);
		if (!p->text) { fputs("There isn't enough memory for so many cards.\n", stderr); exit(2); }
	}
	va_start(args, format);
	const int n = vsnprintf(p->text + p->size, p->room - p->size, format, args);
	va_end(args);
	p->size += (size_t)n;
	return n;
}

/* loop_12, and loop_12_2 if that is there already. Those of the assembler have names of their own. */
static int write_label(pile *to, const label *l)
{
	int n = add(to, l->line ? "%s_%d" : "%s", l->name, l->line);
	if (l->number > 1) n += add(to, "_%d", l->number);
	return n;
}

/* The line of the program, without the blanks around it */
static void write_source(pile *to, const translator *t, demandada_place at, int column)
{
	const char *line = t->files[at.file].text;
	for (int i = 1; i < at.line; i++) line = strchr(line, '\n') + 1;
	size_t indent = strspn(line, " \t"), n = strcspn(line + indent, "\r\n");
	while (n && (line[indent + n - 1] == ' ' || line[indent + n - 1] == '\t')) n--;
	add(to, "%*s-- %.*s", column < 52 ? 52 - column : 1, "", (int)(n > 200 ? 200 : n), line + indent);
}

static void write_card(pile *to, const translator *t, const card *c, int *column)
{
	const int64_t *n = &c->first;
	*column += add(to, "%s", engine_kind_name(c->kind));
	for (const char *w = kinds[c->kind].written; *w; w++, n = &c->second) {
		*column += add(to, " ");
		if (*w == 'P') *column += write_label(to, real(t, c->label));
		else if (*w == 'I') *column += add(to, "\"%s\"", c->text);
		else if (*w == 'F') *column += add(to, "%s", t->routines[c->first].name);
		else if (*w == 'L' && c->truth) *column += add(to, c->first ? "TRUE" : "FALSE");
		else if (*w == 'X') *column += add(to, "%s", engine_exception_name((engine_exception)*n));
		else *column += add(to, "%" PRId64, *n);
	}
}

/* Those that are used get numbers, so that no two of a subprogram have the same name. */
static void number_labels(translator *t, const routine *r)
{
	for (int i = r->first_label; i < r->last_label; i++) {
		label *l = &t->labels[i];
		l->number = 1;
		if (!l->used || l->same >= 0) continue;
		for (int j = r->first_label; j < i; j++)
			if (t->labels[j].used && t->labels[j].same < 0 && t->labels[j].line == l->line && !strcmp(t->labels[j].name, l->name)) l->number++;
	}
}

static int by_card(const void *a, const void *b)
{
	const label *x = *(const label *const *)a, *y = *(const label *const *)b;
	return x->card != y->card ? (x->card > y->card) - (x->card < y->card) : (x > y) - (x < y);
}

static void write_routine(pile *to, translator *t, const routine *r, demandada_place **lines, int *count, int *room)
{
	const label **sorted = malloc(sizeof *sorted * (size_t)(r->last_label - r->first_label + 1));
	int label_count = 0, next = 0, said_file = -1, said_line = 0, column;
	number_labels(t, r);
	for (int i = r->first_label; i < r->last_label; i++)
		if (t->labels[i].used && t->labels[i].same < 0) sorted[label_count++] = &t->labels[i];
	qsort(sorted, (size_t)label_count, sizeof *sorted, by_card);
#define LINE(place) (*lines = more_room(*lines, *count, room, sizeof **lines), (*lines)[(*count)++] = (place))
	if (r != t->routines) {
		column = add(to, "%s: SUBPROGRAM ->%s%c", r->name, r->leaves ? " " : "", r->leaves ? r->leaves : ' ');
		write_source(to, t, r->at, column);
		said_file = r->at.file;
		said_line = r->at.line;
		add(to, "\n");
		LINE(r->at);
	}
	for (int i = r->first; i <= r->last; i++) {
		const demandada_place at = i < r->last ? t->cards[i].at : r->last ? t->cards[r->last - 1].at : r->at;
		for (; next < label_count && sorted[next]->card == i; next++) {
			if (i < r->last && (next + 1 == label_count || sorted[next + 1]->card != i)) break;
			write_label(to, sorted[next]);
			add(to, ":\n");
			LINE(at);
		}
		if (i == r->last) break;
		column = 0;
		if (next < label_count && sorted[next]->card == i) { column = write_label(to, sorted[next++]); column += add(to, ":"); }
		column += add(to, "%*s", column < 16 ? 16 - column : 1, "");
		write_card(to, t, &t->cards[i], &column);
		if (at.line && (at.line != said_line || at.file != said_file)) {
			write_source(to, t, at, column);
			said_line = at.line;
			said_file = at.file;
		}
		add(to, "\n");
		LINE(at);
	}
#undef LINE
	free(sorted);
}

/* For a part of the numbers, as 0..199 is, whoever looks into the store gets the name of what it is kept as. */
static const char *type_name(const type *is)
{
	if (is->form != FORM_INTEGER) return is->name ? is->name : is->host != is ? type_name(is->host) : NULL;
	return is->size == 1 ? is->low < 0 ? "shortint" : "byte" : is->size == 4 ? "longint" : is->high > INT16_MAX ? "word" : "integer";
}

static void write_variables(translator *t, const scope *s, const char *unit, demandada_translation *to, int *room)
{
	for (const object *o = s->first; o; o = o->next) {
		if (o->kind != IS_VARIABLE || !o->global) continue;
		char name[200];
		snprintf(name, sizeof name, "%s%s%s", unit ? unit : "", unit ? "." : "", o->name);
		to->variables = more_room(to->variables, to->variable_count, room, sizeof *to->variables);
		to->variables[to->variable_count++] = (demandada_variable){
			dd_name(t, name, strlen(name)), pc_address(PC_DATA, (unsigned)o->offset), o->type->size, type_name(o->type)
		};
	}
}

/* Only what somebody can get to is written, from the program itself on. What else there is in its units would be in the way: it takes time and room,
 * and a program would be another one whenever something changes that it has nothing to do with. */
static bool *find_used(const translator *t)
{
	bool *used = calloc((size_t)t->routine_count, sizeof *used);
	int *open = malloc(sizeof *open * (size_t)t->routine_count), n = 0;
	if (!used || !open) { free(used); free(open); return NULL; }
	for (used[0] = true, open[n++] = 0; n; ) {
		const routine *r = &t->routines[open[--n]];
		for (int i = r->first; i < r->last; i++) {
			const card *c = &t->cards[i];
			if ((c->kind != CARD_CALL && c->kind != CARD_SUBPROGRAM_ADDRESS) || used[c->first]) continue;
			used[c->first] = true;
			open[n++] = (int)c->first;
		}
	}
	free(open);
	return used;
}

bool dd_write(translator *t, demandada_translation *to)
{
	pile text = { 0 };
	int room = 0, variable_room = 0;
	bool *used = find_used(t);
	if (!used) return false;
	for (int i = 0; i < t->routine_count; i++) if (used[i]) write_routine(&text, t, &t->routines[i], &to->lines, &to->count, &room);
	free(used);
	to->name = t->program;
	to->cards = text.text;
	to->data = malloc((size_t)t->data_size + 1);
	to->texts = malloc((size_t)t->text_size + 1);
	if (!to->data || !to->texts) return false;
	memcpy(to->data, t->data, (size_t)t->data_size);
	memcpy(to->texts, t->texts, (size_t)t->text_size);
	to->data_size = t->data_size;
	to->text_size = t->text_size;
	write_variables(t, t->levels[t->level_count - 1].scope, NULL, to, &variable_room);
	for (const object *unit = t->units; unit; unit = unit->next) write_variables(t, unit->scope, unit->name, to, &variable_room);
	return true;
}

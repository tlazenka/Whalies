/*
 * Reading cards, and writing them (see engine.h).
 */
#include "inside.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const written_on[] = {
#define CARD(name, written, takes, leaves, follows) written,
#include "cards.h"
#define CARD(name, written, takes, leaves, follows) written,
#include "store.h"
};

/* A place in one of the subprograms */
typedef struct { const char *name; int which, place, line; } label;

/* What is being read */
typedef struct {
	engine_program *program;
	engine_subprogram *in;         /* the last one so far */
	engine_complaint *wrong;
	label *labels;
	int label_count, line;
	bool so_far;                   /* the last subprogram doesn't have to be finished */
} reader;

static bool complain(reader *r, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(r->wrong->words, sizeof r->wrong->words, format, args);
	va_end(args);
	r->wrong->line = r->line;
	return false;
}

/* ---- words ---- */

static int lower(char c) { return tolower((unsigned char)c); }

static bool alike(const char *a, const char *b)
{
	while (*a && lower(*a) == lower(*b)) a++, b++;
	return lower(*a) == lower(*b);
}

static char *skip(char *c) { return c + strspn(c, " \t"); }

/* Takes the blanks off the end of what begins there. */
static char *trimmed(char *text)
{
	for (char *end = text + strlen(text); end > text && (end[-1] == ' ' || end[-1] == '\t'); ) *--end = 0;
	return text;
}

/* Cuts the next word off what is left of a line. It is empty at the end. */
static char *next_word(char **rest)
{
	char *word = skip(*rest), *end = word + strcspn(word, " \t");
	*rest = *end ? end + 1 : end;
	*end = 0;
	return word;
}

/* So many letters have to be put in, left out or changed to make one word of the other. */
static size_t apart(const char *a, const char *b)
{
	size_t row[40], n = strlen(b);
	if (n >= 40) return n;
	for (size_t j = 0; j <= n; j++) row[j] = j;
	for (; *a; a++) {
		size_t corner = row[0]++;
		for (size_t j = 1; j <= n; j++) {
			size_t changed = corner + (lower(*a) != lower(b[j - 1])), left_out = (row[j] < row[j - 1] ? row[j] : row[j - 1]) + 1;
			corner = row[j];
			row[j] = changed < left_out ? changed : left_out;
		}
	}
	return row[n];
}

void consider(const char *word, const char *name, const char **best, size_t *distance)
{
	const bool same_first = lower(*word) == lower(*name);  /* Hight is Height, and not Right */
	size_t n = strlen(word), d = apart(word, name);
	for (size_t i = 0; i < n && lower(word[i]) == lower(name[i]); i++)
		if (i + 1 == n && n > 2) d = 1;                /* ADD is ADD_INTEGER */
	if (d > n / 3 + same_first || d * 2 + !same_first >= *distance) return;
	*best = name;
	*distance = d * 2 + !same_first;
}

static bool unknown(reader *r, const char *what, const char *word, const char *best)
{
	return best ? complain(r, "There is no %s %s. %s is one.", what, word, best) : complain(r, "There is no %s %s.", what, word);
}

/* ---- what is written on a card ---- */

/* As in Ada, 1_000_000 is a million. */
static bool number(const char *word, int64_t *n)
{
	bool less = *word == '-';
	if (*word == '-' || *word == '+') word++;
	if (!isdigit((unsigned char)*word)) return false;
	*n = 0;
	for (; *word; word++) {
		if (*word == '_' && isdigit((unsigned char)word[1])) word++;
		if (!isdigit((unsigned char)*word)) return false;
		int digit = less ? '0' - *word : *word - '0';
		if (less ? *n < (INT64_MIN - digit) / 10 : *n > (INT64_MAX - digit) / 10) return false;
		*n = *n * 10 + digit;
	}
	return true;
}

/* A text is in quotes, and a quote in it is there twice. */
static char *quoted(char **rest)
{
	char *text = skip(*rest), *to = text, *from = text + 1;
	if (*text != '"') return NULL;
	for (; *from != '"' || from[1] == '"'; from++) {
		if (!*from) return NULL;
		if (*from == '"') from++;
		*to++ = *from;
	}
	*rest = from + 1;
	*to = 0;
	return text;
}

static bool exception(reader *r, const char *word, engine_card *card)
{
	const char *best = NULL;
	size_t distance = SIZE_MAX;
	for (int e = RAISED_NOTHING + 1; e < RAISED_KINDS; e++)
		if (alike(word, engine_exception_name((engine_exception)e))) { card->first = e; return true; }
	for (int e = RAISED_NOTHING + 1; e < RAISED_KINDS; e++) consider(word, engine_exception_name((engine_exception)e), &best, &distance);
	return unknown(r, "exception", word, best);
}

/* An instruction of the processor. There is room for one on every card. */
static bool read_instruction(reader *r, engine_card *card, char **rest)
{
	engine_program *p = r->program;
	char wrong[200];
	card->text = quoted(rest);
	if (!card->text) return complain(r, "%s needs %s in quotes.", engine_kind_name(card->kind), card->kind == CARD_CONDITION ? "a question" : "an instruction");
	if (card->kind == CARD_CONDITION) {
		card->first = processor_question(card->text);
		return card->first >= 0 || complain(r, "There is no question \"%s\" for the flags.", card->text);
	}
	card->first = p->instruction_count;
	return processor_read(card->text, &p->instructions[p->instruction_count++], wrong, sizeof wrong) || complain(r, "%s", wrong);
}

static bool read_operands(reader *r, engine_card *card, char *rest)
{
	const char *name = engine_kind_name(card->kind);
	int64_t *n = &card->first;
	for (const char *w = written_on[card->kind]; *w; w++) {
		if (*w == 'I') {
			if (!read_instruction(r, card, &rest)) return false;
			continue;
		}
		if (*w == 'S') {
			if (!(card->text = quoted(&rest))) return complain(r, "%s needs a text in quotes.", name);
			continue;
		}
		const char *word = next_word(&rest), *needs = "";
		bool good = true;
		switch (*w) {
		case 'L':
			needs = "a number, or TRUE or FALSE";
			card->truth = alike(word, "TRUE") || alike(word, "FALSE");
			if (card->truth) *n = alike(word, "TRUE");
			else good = number(word, n);
			break;
		case 'N': needs = written_on[card->kind][1] ? "two numbers, the first and the last" : "a number"; good = number(word, n); break;
		case 'V': needs = "to know where the variable is, and the lowest on the stack is 0"; good = number(word, n) && *n >= 0; break;
		case 'C': needs = "to know what it is about, and what has been captured first is 0"; good = number(word, n) && *n >= 0; break;
		case 'P': needs = "a place to go to"; good = *word; card->text = word; break;      /* these two are looked up later */
		case 'F': needs = "a subprogram"; good = *word; card->text = word; break;
		case 'X': needs = "an exception"; good = *word; if (good && !exception(r, word, card)) return false; break;
		}
		if (!good) return complain(r, *word ? "%s needs %s, and not %s." : "%s needs %s.", name, needs, word);
		n = &card->second;
	}
	rest = skip(rest);
	return !*rest || complain(r, "There is more on this %s than goes on it: %s", name, rest);
}

/* ---- subprograms ---- */

static bool read_types(reader *r, const char **at, int deep, int *layer);

/* N, T, ^N, or (N T -> N). False if there is none of these, and then `at` is where it was. */
static bool read_type(reader *r, const char **at, int deep, int *type)
{
	const char *c = *at;
	int of, takes, leaves;
	if (deep > MUCH) return false;
	switch (lower(*c++)) {
	case 'n': *type = NUMBER; break;
	case 't': *type = TRUTH; break;
	case '^':
		if (!read_type(r, &c, deep + 1, &of)) return false;
		*type = type_of(r->program, 'R', of, 0, 0);
		break;
	case '(':
		if (!read_types(r, &c, deep + 1, &takes) || *c++ != '-' || *c++ != '>') return false;
		if (!read_types(r, &c, deep + 1, &leaves) || *c++ != ')') return false;
		*type = type_of(r->program, 'F', 0, takes, leaves);
		break;
	default: return false;
	}
	*at = c;
	return true;
}

/* As many of them as there are. The last one is on top. */
static bool read_types(reader *r, const char **at, int deep, int *layer)
{
	int type;
	for (*layer = 0; ; *layer = layer_with(r->program, *layer, type)) {
		*at += strspn(*at, " \t");
		if (!read_type(r, at, deep, &type)) return true;
		if (r->program->layers[*layer].height == MUCH) return false;
	}
}

/* From here on the cards are those of another subprogram. On its card is what that captures, takes and leaves: [^N] N -> T */
static bool begin_subprogram(reader *r, const char *name, const char *rest, const char *words)
{
	const char *at = rest + strspn(rest, " \t");
	engine_subprogram *last = r->in;
	int captures = 0, takes, leaves;
	if (!types_room(r->program, (int)strlen(rest) + 1)) return complain(r, "There isn't enough memory for this SUBPROGRAM.");
	bool good = *at != '[' || (at++, read_types(r, &at, 0, &captures) && *at++ == ']');
	good = good && read_types(r, &at, 0, &takes) && *at++ == '-' && *at++ == '>' && read_types(r, &at, 0, &leaves) && !*at;
	if (!good)
		return complain(r, "SUBPROGRAM needs what it captures, takes and leaves, such as [^N] N (N -> T) -> T%s%s. N is a number, T a truth, ^N a "
		                   "reference to a number, and (N -> T) a closure.", *rest ? ", and not " : "", rest);
	for (int i = 1; name && i < r->program->count; i++) {
		const engine_subprogram *other = &r->program->subprograms[i];
		if (other->name && alike(other->name, name)) return complain(r, "The subprogram in line %d is called %s, too.", other->line, other->name);
	}
	r->in = &r->program->subprograms[r->program->count++];
	*r->in = (engine_subprogram){ .name = name, .words = words, .line = r->line, .captures = captures, .takes = takes, .leaves = leaves,
	                              .cards = last->cards + last->count };
	return true;
}

/* ---- lines ---- */

/* Cuts off what is said beside a card, and returns it, or NULL. */
static char *said(char *line)
{
	bool in_quotes = false;
	for (; *line; line++) {
		if (*line == '"') in_quotes = !in_quotes;
		if (in_quotes || line[0] != '-' || line[1] != '-') continue;
		*line = 0;
		return trimmed(line[2] == ' ' ? line + 3 : line + 2);
	}
	return NULL;
}

/* The name of a place, which is a name for the subprogram if that begins there */
static bool check_name(reader *r, const char *name)
{
	if (isalpha((unsigned char)*name) && !strpbrk(name, " \t")) return true;
	return complain(r, *name ? "The name of a place is one word that begins with a letter, and not %s."
	                         : "A place has its name before the colon.", name);
}

static bool add_label(reader *r, const char *name)
{
	const int which = r->program->count - 1;
	for (int i = 0; i < r->label_count; i++)
		if (r->labels[i].which == which && alike(r->labels[i].name, name))
			return complain(r, "The place in line %d is called %s, too.", r->labels[i].line, r->labels[i].name);
	r->labels[r->label_count++] = (label){ .name = name, .which = which, .place = r->in->count, .line = r->line };
	return true;
}

static bool read_line(reader *r, char *line)
{
	char *words = said(line), *colon = line + strcspn(line, ":\"");
	const char *name = NULL, *best = NULL;
	line = skip(line);
	if (*colon == ':') {
		*colon = 0;
		name = trimmed(line);
		if (!check_name(r, name)) return false;
		line = skip(colon + 1);
	}
	if (!*line) return !name || add_label(r, name);

	const char *word = next_word(&line);
	size_t distance = SIZE_MAX;
	for (int kind = 0; kind < CARD_KINDS; kind++) {
		if (!alike(word, engine_kind_name((engine_kind)kind))) continue;
		if (kind == CARD_SUBPROGRAM) return begin_subprogram(r, name, trimmed(line), words);
		if (name && !add_label(r, name)) return false;
		engine_card *card = &r->in->cards[r->in->count++];
		*card = (engine_card){ .kind = (engine_kind)kind, .line = r->line, .words = words };
		return read_operands(r, card, line);
	}
	for (int kind = 0; kind < CARD_KINDS; kind++) consider(word, engine_kind_name((engine_kind)kind), &best, &distance);
	return unknown(r, "card", word, best);
}

/* Now all the places are known, and all the subprograms. Whoever is still writing can go to a place that isn't there yet. These are
 * behind the end, one after the other. */
static bool find_place(reader *r, int which, engine_card *card)
{
	engine_subprogram *in = &r->program->subprograms[which];
	const char *best = NULL, *word = card->text;
	size_t distance = SIZE_MAX;
	card->text = NULL;
	if (number(word, &card->first)) return true;
	for (int i = 0; i < r->label_count; i++)
		if (r->labels[i].which == which && alike(word, r->labels[i].name)) { card->first = r->labels[i].place; return true; }
	if (in->unfinished) {
		card->first = in->count + ++in->missing;
		r->labels[r->label_count++] = (label){ .name = word, .which = which, .place = (int)card->first, .line = card->line };
		return true;
	}
	for (int i = 0; i < r->label_count; i++) if (r->labels[i].which == which) consider(word, r->labels[i].name, &best, &distance);
	r->line = card->line;
	return unknown(r, "place called", word, best);
}

static bool find_subprogram(reader *r, engine_card *card)
{
	const char *best = NULL, *word = card->text;
	size_t distance = SIZE_MAX;
	card->text = NULL;
	if (number(word, &card->first)) return true;
	for (int i = 1; i < r->program->count; i++) {
		const char *name = r->program->subprograms[i].name;
		if (name && alike(word, name)) { card->first = i; return true; }
		if (name) consider(word, name, &best, &distance);
	}
	r->line = card->line;
	return unknown(r, "subprogram called", word, best);
}

static bool read_all(reader *r)
{
	engine_program *p = r->program;
	for (char *line = p->source, *next; line; line = next) {
		next = strchr(line, '\n');
		if (next) *next++ = 0;
		line[strcspn(line, "\r")] = 0;
		r->line++;
		if (!read_line(r, line)) return false;
	}
	r->in->unfinished = r->so_far && p->count > 1;
	for (int i = 0; i < p->count; i++)
		for (engine_card *card = p->subprograms[i].cards, *end = card + p->subprograms[i].count; card < end; card++) {
			if (*written_on[card->kind] == 'P' && !find_place(r, i, card)) return false;
			if (*written_on[card->kind] == 'F' && !find_subprogram(r, card)) return false;
		}
	return engine_look(p, r->wrong);
}

static engine_program *read_program(const char *text, bool so_far, engine_complaint *wrong)
{
	size_t lines = 1, size = strlen(text) + 1;
	for (const char *c = text; *c; c++) lines += *c == '\n';
	engine_program *p = calloc(1, sizeof *p);
	reader r = { .program = p, .wrong = wrong, .labels = malloc(sizeof *r.labels * lines * 2), .so_far = so_far };
	*wrong = (engine_complaint){ .which = -1, .card = -1 };
	if (p) {
		p->source = malloc(size);
		p->subprograms = calloc(lines + 1, sizeof *p->subprograms);
		if (p->subprograms) p->subprograms->cards = malloc(sizeof *p->subprograms->cards * lines);
		p->instructions = malloc(sizeof *p->instructions * lines);
	}
	bool good = p && p->source && p->subprograms && p->subprograms->cards && p->instructions && r.labels && types_room(p, 2);
	if (good) {
		memcpy(p->source, text, size);
		type_of(p, 'N', 0, 0, 0);
		type_of(p, 'T', 0, 0, 0);
		p->layers[p->layer_count++] = (engine_layer){ .height = 0 };
		r.in = p->subprograms;
		p->count = 1;
		good = read_all(&r);
	} else {
		complain(&r, "There isn't enough memory to read %zu lines.", lines);
	}
	free(r.labels);
	if (good) return p;
	engine_free(p);
	return NULL;
}

engine_program *engine_read(const char *text, engine_complaint *wrong) { return read_program(text, false, wrong); }
engine_program *engine_read_so_far(const char *text, engine_complaint *wrong) { return read_program(text, true, wrong); }

void engine_free(engine_program *p)
{
	if (!p) return;
	if (p->subprograms) {
		free(p->subprograms->cards);                   /* those of the others are in there, too */
		free(p->subprograms->before);
	}
	free(p->subprograms);
	free(p->types);
	free(p->layers);
	free(p->source);
	free(p->instructions);
	free(p);
}

/* ---- writing ---- */

static void write_card(pen *to, const engine_program *p, const engine_card *card)
{
	const int64_t *number = &card->first;
	pen_write(to, "%s", engine_kind_name(card->kind));
	for (const char *w = written_on[card->kind]; *w; w++, number = &card->second) {
		pen_write(to, " ");
		if (*w == 'S' || *w == 'I') {
			pen_write(to, "\"");
			for (const char *c = card->text; *c; c++) pen_write(to, *c == '"' ? "\"\"" : "%c", *c);
			pen_write(to, "\"");
		}
		else if (*w == 'X') pen_write(to, "%s", engine_exception_name((engine_exception)*number));
		else if (*w == 'L' && card->truth) pen_write(to, *number ? "TRUE" : "FALSE");
		else if (*w == 'F' && p->subprograms[*number].name) pen_write(to, "%s", p->subprograms[*number].name);
		else pen_write(to, "%" PRId64, *number);
	}
}

int engine_write_card(const engine_program *p, const engine_card *card, char *text, size_t size)
{
	pen to = { text, size, 0 };
	write_card(&to, p, card);
	return (int)to.n;
}

static void write_subprogram(pen *to, const engine_program *p, const engine_subprogram *is)
{
	if (is->name) pen_write(to, "%s: ", is->name);
	pen_write(to, "SUBPROGRAM ");
	if (is->captures) {
		pen_write(to, "[");
		write_layer(to, p, is->captures);
		pen_write(to, "] ");
	}
	write_layer(to, p, is->takes);
	pen_write(to, "%s->%s", is->takes ? " " : "", is->leaves ? " " : "");
	write_layer(to, p, is->leaves);
}

int engine_write_subprogram(const engine_program *p, int which, char *text, size_t size)
{
	pen to = { text, size, 0 };
	write_subprogram(&to, p, &p->subprograms[which]);
	return (int)to.n;
}

int engine_write(const engine_program *p, char *text, size_t size)
{
	pen to = { text, size, 0 };
	if (size) *text = 0;
	for (int i = 0; i < p->count; i++) {
		const engine_subprogram *is = &p->subprograms[i];
		if (i) {
			write_subprogram(&to, p, is);
			pen_write(&to, "\n");
		}
		for (int at = 0; at < is->count; at++) {
			write_card(&to, p, &is->cards[at]);
			pen_write(&to, "\n");
		}
	}
	return (int)to.n;
}

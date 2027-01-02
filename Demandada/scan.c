/*
 * The translator, first part: cuts a program into words, one at a time (see parts.h).
 */
#include "parts.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

/* These don't ask what language the computer speaks, as isalpha() does. */
static bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c; }

int dd_digit(char c)
{
	c = lower(c);
	return is_digit(c) ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : 99;
}

/* ---- room, and complaints ---- */

void *dd_keep(translator *t, size_t size)
{
	void **piece = calloc(1, sizeof *piece * 2 + size);        /* two, so that what comes after it can be anything */
	if (!piece) { fputs("There isn't enough memory for this program.\n", stderr); exit(2); }
	*piece = t->pieces;
	t->pieces = piece;
	return piece + 2;
}

bool dd_complain(translator *t, demandada_place at, const char *format, ...)
{
	va_list args;
	if (t->failed) return false;
	t->failed = true;
	t->reached = false;
	t->wrong->at = at;
	snprintf(t->wrong->file, sizeof t->wrong->file, "%s", t->files[at.file].name);
	va_start(args, format);
	vsnprintf(t->wrong->words, sizeof t->wrong->words, format, args);
	va_end(args);
	t->word = (word){ .kind = WORD_END, .at = at };
	return false;
}

/* ---- names ---- */

const char *dd_name(translator *t, const char *text, size_t length)
{
	size_t at = 5381;
	for (size_t i = 0; i < length; i++) at = at * 33 + (unsigned char)lower(text[i]);
	if (t->name_count * 2 >= t->name_room) {
		const int room = t->name_room;
		const char **old = t->names;
		t->name_room = room ? room * 2 : 1024;
		t->names = dd_keep(t, sizeof *t->names * (size_t)t->name_room);
		t->name_count = 0;
		for (int i = 0; i < room; i++) {
			if (!old[i]) continue;
			size_t to = 5381;
			for (const char *c = old[i]; *c; c++) to = to * 33 + (unsigned char)*c;
			for (to %= (size_t)t->name_room; t->names[to]; to = (to + 1) % (size_t)t->name_room) { }
			t->names[to] = old[i];
			t->name_count++;
		}
	}
	for (at %= (size_t)t->name_room; t->names[at]; at = (at + 1) % (size_t)t->name_room) {
		size_t i = 0;
		while (i < length && t->names[at][i] == lower(text[i])) i++;
		if (i == length && !t->names[at][i]) return t->names[at];
	}
	char *name = dd_keep(t, length + 1);
	for (size_t i = 0; i < length; i++) name[i] = lower(text[i]);
	t->name_count++;
	return t->names[at] = name;
}

/* ---- showing ---- */

const char *dd_word_name(word_kind kind)
{
	static const char *const names[] = {
		"the end", "a name", "a number", "a text",
#define X(sign, text) text,
		SIGNS(X)
#undef X
#define X(word) #word,
		RESERVED_WORDS(X)
#undef X
	};
	return names[kind];
}

const char *dd_shown(const word *w, char room[64])
{
	if (w->kind == WORD_END) return "the end of the program";
	if (w->kind == WORD_TEXT) return "this text";
	if (w->kind == WORD_NUMBER) return "this number";
	snprintf(room, 64, w->kind == WORD_NAME ? "%.60s" : "\"%.58s\"", w->kind == WORD_NAME ? w->name : dd_word_name(w->kind));
	return room;
}

/* ---- words ---- */

void dd_open(translator *t, const char *name, const char *text)
{
	t->files[t->file_count] = (source){ .name = name, .text = text, .at = text, .line = text, .number = 1 };
	t->file = t->file_count++;
}

static demandada_place here(const translator *t, size_t length)
{
	const source *s = &t->files[t->file];
	return (demandada_place){ t->file, s->number, (int)(s->at - s->line) + 1, (int)length };
}

/* {$R-,S-}: what the compiler is told. Most of it makes no difference here. */
static void told(translator *t, const char *c)
{
	for (c += 2; *c && *c != '}' && *c != '*'; c++) {
		const char which = lower(*c);
		if (!is_letter(*c)) continue;
		if (c[1] != '+' && c[1] != '-') {
			if (strchr("mcd", which)) return;                     /* how large the stack is, and the like */
			dd_complain(t, here(t, 1), "Of what begins with {$, only letters with a \"+\" or a \"-\" are in Demandada.");
			return;
		}
		const bool on = *++c == '+';
		if (which == 'r') t->range_checks = on;
		if (which == 'q') t->overflow_checks = on;
		if (which == 'f') t->far_calls = on;
		if (which == 'a') t->word_align = on;
		if (which == 'b' && on) { dd_complain(t, here(t, 1), "With \"and\" and \"or\" the second condition is only asked for if the first doesn't say it all: {$B-}."); return; }
	}
}

/* Goes over blanks and comments. */
static void skip(translator *t)
{
	source *s = &t->files[t->file];
	for (;;) {
		if (*s->at == '\n') {
			s->line = ++s->at;
			s->number++;
		} else if (*s->at == ' ' || *s->at == '\t' || *s->at == '\r' || *s->at == '\f' || *s->at == 26) s->at++;
		else if (*s->at == '{' || (*s->at == '(' && s->at[1] == '*')) {
			const bool brace = *s->at == '{';
			const demandada_place at = here(t, brace ? 1 : 2);
			if (s->at[brace ? 1 : 2] == '$') told(t, s->at + (brace ? 0 : 1));
			if (t->failed) return;
			for (s->at += brace ? 1 : 2; brace ? *s->at != '}' : s->at[0] != '*' || s->at[1] != ')'; s->at++) {
				if (!*s->at) { dd_complain(t, at, "This comment has no end."); return; }
				if (*s->at == '\n') { s->line = s->at + 1; s->number++; }
			}
			s->at += brace ? 1 : 2;
		} else return;
	}
}

static void add_name(translator *t)
{
	source *s = &t->files[t->file];
	size_t n = 0;
	while (is_letter(s->at[n]) || is_digit(s->at[n])) n++;
	t->word.kind = WORD_NAME;
	t->word.name = dd_name(t, s->at, n);
	for (int kind = WORD_and; kind < WORD_KINDS; kind++)
		if (!strcmp(t->word.name, dd_word_name((word_kind)kind))) t->word.kind = (word_kind)kind;
	t->word.at.length = (int)n;
	s->at += n;
}

/* 10 or $0A */
static void add_number(translator *t)
{
	source *s = &t->files[t->file];
	const char *c = s->at;
	const int base = *c == '$' ? 16 : 10;
	int64_t n = 0;
	if (base == 16) c++;
	const char *first = c;
	for (; dd_digit(*c) < base; c++) n = n > UINT32_MAX ? n : n * base + dd_digit(*c);
	t->word.kind = WORD_NUMBER;
	t->word.number = base == 16 && n > INT32_MAX && n <= UINT32_MAX ? (int32_t)(uint32_t)n : n;
	t->word.at.length = (int)(c - s->at);
	if (c == first) dd_complain(t, here(t, 1), "After \"$\" comes a number with the digits 0 to 9 and A to F.");
	else if ((*c == '.' && is_digit(c[1])) || (base == 10 && (*c == 'e' || *c == 'E'))) dd_complain(t, here(t, (size_t)(c - s->at) + 1), "Numbers with a point are not in Demandada.");
	else if (is_letter(*c)) dd_complain(t, here(t, (size_t)(c - s->at) + 1), "This is neither a number nor a name.");
	else if (n > (base == 16 ? (int64_t)UINT32_MAX : INT32_MAX)) dd_complain(t, here(t, (size_t)(c - s->at)), "This number is too large. There is room for 32 bits.");
	s->at = c;
}

/* 'It''s' and #13#10, and both after one another */
static void add_text(translator *t)
{
	source *s = &t->files[t->file];
	const char *c = s->at;
	char *text = dd_keep(t, strcspn(c, "\n") + 1);
	int n = 0;
	while (*c == '\'' || *c == '#') {
		if (*c == '#') {
			int code = 0, digits = 0;
			const int base = c[1] == '$' ? 16 : 10;
			for (c += base == 16 ? 2 : 1; dd_digit(*c) < base; c++, digits++) code = code > 255 ? code : code * base + dd_digit(*c);
			if (!digits || code > 255) { dd_complain(t, here(t, 1), "After \"#\" comes the number of a character, from 0 to 255."); return; }
			text[n++] = (char)code;
			continue;
		}
		for (c++; *c != '\'' || c[1] == '\''; c++) {
			if (!*c || *c == '\n' || *c == '\r') { dd_complain(t, here(t, 1), "This text has no ' at its end. It has to be in the same line."); return; }
			if (*c == '\'') c++;
			text[n++] = *c;
		}
		c++;
	}
	t->word.kind = WORD_TEXT;
	t->word.text = text;
	t->word.length = n;
	t->word.at.length = (int)(c - s->at);
	s->at = c;
}

static void add_sign(translator *t)
{
	static const struct { word_kind kind; const char *text; } signs[] = {
#define X(sign, text) { SIGN_##sign, text },
		SIGNS(X)
#undef X
	};
	source *s = &t->files[t->file];
	size_t longest = 0;
	for (size_t i = 0; i < sizeof signs / sizeof *signs; i++) {
		const size_t n = strlen(signs[i].text);
		if (n > longest && !strncmp(s->at, signs[i].text, n)) { longest = n; t->word.kind = signs[i].kind; }
	}
	t->word.at.length = (int)longest;
	s->at += longest;
	if (!longest) dd_complain(t, here(t, 1), "This sign is not in Demandada.");
}

void dd_next(translator *t)
{
	t->last = t->word;
	if (t->failed) return;
	skip(t);
	if (t->failed) return;
	const char *c = t->files[t->file].at;
	t->word = (word){ .kind = WORD_END, .at = here(t, 0) };
	if (is_letter(*c)) add_name(t);
	else if (is_digit(*c) || *c == '$') add_number(t);
	else if (*c == '\'' || *c == '#') add_text(t);
	else if (*c) add_sign(t);
}

bool dd_take(translator *t, word_kind kind)
{
	if (t->word.kind != kind) return false;
	dd_next(t);
	return true;
}

bool dd_expect(translator *t, word_kind kind, const char *where)
{
	char room[64];
	if (dd_take(t, kind)) return true;
	return dd_complain(t, t->word.at, kind < SIGN_SEMICOLON ? "There has to be %s%s, and not %s." : "There has to be \"%s\"%s, and not %s.", dd_word_name(kind), where,
	                   dd_shown(&t->word, room));
}

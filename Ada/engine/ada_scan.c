/*
 * The translator, first step: cuts a program into words (see ada_tree.h).
 */
#include "ada_tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* These don't ask what language the computer speaks, as isalpha() does. */
static bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c; }

bool ada_same(const char *a, const char *b)
{
	while (*a && lower(*a) == lower(*b)) a++, b++;
	return lower(*a) == lower(*b);
}

const char *ada_word_name(word_kind kind)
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

char *ada_room(translator *t)
{
	t->last_shown = (t->last_shown + 1) % (int)(sizeof t->shown / sizeof t->shown[0]);
	return t->shown[t->last_shown];
}

const char *ada_shown(translator *t, const word *w)
{
	char *text = ada_room(t);
	if (w->kind == WORD_END) return "the end of the program";
	if (w->kind == WORD_TEXT) return "this text";
	if (w->kind == WORD_NAME || w->kind == WORD_NUMBER) snprintf(text, sizeof t->shown[0], "%.70s", w->text);
	else snprintf(text, sizeof t->shown[0], "\"%s\"", ada_word_name(w->kind));
	return text;
}

/* These end a line, and so a text or a comment: 2.2 (2). Only the last one is counted as a new line. */
static const char ends_line[] = "\r\v\f\n";

/* Where the scanner is */
typedef struct {
	translator *t;
	const char *at, *line;
	int number;
} scanner;

/* The next word is so long. It gets a copy of its text, or of a part of that. */
static word *add_word(scanner *s, word_kind kind, size_t length, const char *text, size_t text_length)
{
	translator *t = s->t;
	word *w = &t->words[t->word_count++];
	char *copy = t->copies + t->copied;
	memcpy(copy, text, text_length);
	copy[text_length] = 0;
	t->copied += text_length + 1;
	*w = (word){ .kind = kind, .text = copy, .line = s->number, .column = (int)(s->at - s->line) + 1, .length = (int)length };
	s->at += length;
	return w;
}

/* Something that isn't a word */
static bool wrong(scanner *s, size_t length, const char *words)
{
	const word at = { .line = s->number, .column = (int)(s->at - s->line) + 1, .length = (int)length };
	return ada_complain(s->t, &at, "%s", words);
}

static bool add_name(scanner *s)
{
	size_t n = 0;
	while (is_letter(s->at[n]) || is_digit(s->at[n]) || s->at[n] == '_') n++;
	for (size_t i = 0; i < n; i++)
		if (s->at[i] == '_' && (i + 1 == n || s->at[i + 1] == '_'))
			return wrong(s, n, "A _ in a name stands between two letters or digits.");
	word *w = add_word(s, WORD_NAME, n, s->at, n);
	for (int kind = SIGN_LABEL + 1; kind < WORD_KINDS; kind++)
		if (ada_same(w->text, ada_word_name((word_kind)kind))) w->kind = (word_kind)kind;
	return true;
}

/* 10, 1_000 or 1E3. What there is more of in Ada has a point or a # in it. */
static bool add_number(scanner *s)
{
	const char *c = s->at;
	int64_t number = 0;
	bool fits = true;
	for (; is_digit(*c) || (*c == '_' && is_digit(c[1])); c++)
		if (*c != '_') fits = fits && number_multiply(number, 10, &number) && number_add(number, *c - '0', &number);
	if (*c == '#' || (*c == '.' && is_digit(c[1])))
		return wrong(s, (size_t)(c - s->at) + 1, "Numbers with a \".\" or a \"#\" are not in this part of Ada.");
	if ((*c == 'e' || *c == 'E') && (is_digit(c[1]) || (c[1] == '+' && is_digit(c[2])))) {
		int tens = 0;
		for (c += c[1] == '+' ? 2 : 1; is_digit(*c) || (*c == '_' && is_digit(c[1])); c++)
			if (*c != '_' && tens < 100) tens = tens * 10 + *c - '0';
		while (tens-- > 0) fits = fits && number_multiply(number, 10, &number);
	}
	if (is_letter(*c) || *c == '_')
		return wrong(s, (size_t)(c - s->at) + 1, "This is neither a number nor a name.");
	if (!fits) return wrong(s, (size_t)(c - s->at), "This number is too large. There is room for 64 bits.");
	add_word(s, WORD_NUMBER, (size_t)(c - s->at), s->at, (size_t)(c - s->at))->number = number;
	return true;
}

/* A quote in a text is there twice, and stays like that: this is how the cards have it, too. */
static bool add_text(scanner *s)
{
	size_t n = 1;
	while (s->at[n] != '"' || s->at[n + 1] == '"') {
		if (!s->at[n] || strchr(ends_line, s->at[n])) return wrong(s, 1, "This text has no \" at its end. It has to be in the same line.");
		if ((unsigned char)s->at[n] < ' ' || s->at[n] == 127) return wrong(s, n + 1, "There is a tab in this text, or another sign that nobody can see.");
		n += s->at[n] == '"' ? 2 : 1;
	}
	add_word(s, WORD_TEXT, n + 1, s->at + 1, n - 1);
	return true;
}

/* What somebody could write who knows another language */
static const char *foreign(const char *c)
{
	static const struct { const char *sign, *words; } known[] = {
		{ "==", "\"=\" compares two values in Ada, and not \"==\"." },
		{ "!=", "\"/=\" is for values that are not the same, and not \"!=\"." },
		{ "<>", "\"<>\" is not in this part of Ada. \"/=\" is for values that are not the same." },
		{ ">>", "\">>\" is not in this part of Ada." },
		{ "&&", "\"and then\" joins two conditions in Ada, and not \"&&\"." },
		{ "||", "\"or else\" joins two conditions in Ada, and not \"||\"." },
		{ "%", "\"rem\" and \"mod\" are what is left over, and not \"%\"." },
		{ "//", "\"--\" begins a comment in Ada, and not \"//\"." },
		{ "/*", "\"--\" begins a comment in Ada, and not \"/*\"." },
		{ "#", "\"--\" begins a comment in Ada, and not \"#\"." },
		{ "{", "Statements are between \"begin\", \"then\" or \"loop\" and an \"end\", and not in braces." },
		{ "}", "Statements are between \"begin\", \"then\" or \"loop\" and an \"end\", and not in braces." },
		{ "[", "\"[\" is not in this part of Ada." },
		{ "]", "\"]\" is not in this part of Ada." },
		{ "@", "\"@\" is not in this part of Ada." },
		{ "!", "\"not\" is the opposite of a condition in Ada, and not \"!\"." },
		{ "'", "A character such as 'x' is not in this part of Ada. A text is between two \"." },
	};
	for (size_t i = 0; i < sizeof known / sizeof *known; i++)
		if (!strncmp(c, known[i].sign, strlen(known[i].sign))) return known[i].words;
	return NULL;
}

static bool add_sign(scanner *s)
{
	static const struct { word_kind kind; const char *text; } signs[] = {
#define X(sign, text) { SIGN_##sign, text },
		SIGNS(X)
#undef X
	};
	const translator *t = s->t;
	const word_kind last = t->word_count ? t->words[t->word_count - 1].kind : WORD_END;
	const char *words = foreign(s->at);
	size_t longest = 0;
	word_kind kind = WORD_END;
	/* After a name or a bracket a ' is for an attribute, and so it is after "range" in Side'Range'... */
	if (*s->at == '\'' && (last == WORD_NAME || last == WORD_NUMBER || last == WORD_TEXT || last == SIGN_CLOSE || last == WORD_range)) words = NULL;
	if (words) return wrong(s, strspn(s->at, "=!<>&|/*") > 1 ? 2 : 1, words);
	for (size_t i = 0; i < sizeof signs / sizeof *signs; i++) {
		const size_t n = strlen(signs[i].text);
		if (n > longest && !strncmp(s->at, signs[i].text, n)) longest = n, kind = signs[i].kind;
	}
	if (!longest) return wrong(s, 1, "This sign is not in this part of Ada. Names have the letters from A to Z, digits and \"_\".");
	add_word(s, kind, longest, s->at, longest);
	return true;
}

/* There is always room for two more: one word, and the end. */
static bool has_room(translator *t)
{
	if (t->word_count + 2 <= t->word_room) return true;
	word *more = realloc(t->words, sizeof *more * (size_t)(t->word_room * 2 + 64));
	if (!more) return false;
	t->words = more;
	t->word_room = t->word_room * 2 + 64;
	return true;
}

/* False: there isn't enough memory, or something isn't a word. */
bool ada_scan(translator *t)
{
	scanner s = { .t = t, .at = t->source, .line = t->source, .number = 1 };
	t->copies = malloc(strlen(t->source) * 2 + 2);         /* each word has a letter at least, and a 0 */
	if (!t->copies || !has_room(t)) return false;
	for (;;) {
		s.at += strspn(s.at, " \t\r\v\f");
		if (*s.at == '\n') {
			s.line = ++s.at;
			s.number++;
		} else if (s.at[0] == '-' && s.at[1] == '-') {
			s.at += strcspn(s.at, ends_line);
		} else if (!*s.at) {
			add_word(&s, WORD_END, 0, "", 0);
			return !t->failed;
		} else {
			const bool good = is_letter(*s.at) ? add_name(&s) : is_digit(*s.at) ? add_number(&s) : *s.at == '"' ? add_text(&s) : add_sign(&s);
			if (!good || !has_room(t)) return false;
		}
	}
}

/*
 * demandada_word() against the translator: both have to cut a text at the same places. And a text that somebody is still writing is cut, too, without
 * leaving anything out.
 *
 *     demandada_words_test FILE.PAS...
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parts.h"

static int wrong;

static char *read_file(const char *path)
{
	static char text[0x40000];
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(2); }
	text[fread(text, 1, sizeof text - 1, f)] = 0;
	fclose(f);
	return text;
}

static demandada_kind kind_of(word_kind kind)
{
	return kind == WORD_END ? DEMANDADA_NO_WORD : kind == WORD_NAME ? DEMANDADA_NAME : kind == WORD_NUMBER ? DEMANDADA_NUMBER
	       : kind == WORD_TEXT ? DEMANDADA_TEXT : kind < WORD_and ? DEMANDADA_SIGN : DEMANDADA_RESERVED;
}

/* Returns how many words there are. */
static int like_the_translator(const char *path, const char *text)
{
	demandada_complaint said = { .at = { 0 } };
	translator *t = calloc(1, sizeof *t);
	int n = 0, at = 0, length = 0, line = 1, begins = 0, seen = 0;
	if (!t) exit(2);
	t->wrong = &said;
	dd_open(t, path, text);
	for (;;) {
		demandada_kind kind;
		dd_next(t);
		do kind = demandada_word(text, &at, &length); while (kind == DEMANDADA_REMARK && (at += length));
		for (; seen < at; seen++) if (text[seen] == '\n') { line++; begins = seen + 1; }
		if (kind != kind_of(t->word.kind) || (kind && (line != t->word.at.line || at - begins + 1 != t->word.at.column || length != t->word.at.length))) {
			printf("%s:%d:%d: the translator has another word here (%d:%d, %d long)%s%s\n", path, line, at - begins + 1, t->word.at.line, t->word.at.column,
			       t->word.at.length, t->failed ? ": " : "", said.words);
			wrong++;
			break;
		}
		if (!kind) break;
		at += length;
		n++;
		if (t->word.kind != WORD_asm) continue;
		/* What comes now is cut by the assembler (assemble.c). */
		while ((kind = demandada_word(text, &at, &length)) && !(kind == DEMANDADA_RESERVED && length == 3 && !memcmp(text + at, "end", 3))) at += length;
		for (source *s = t->files; s->at < text + at; s->at++) if (*s->at == '\n') { s->line = s->at + 1; s->number++; }
	}
	while (t->pieces) { void *next = *(void **)t->pieces; free(t->pieces); t->pieces = next; }
	free(t);
	return n;
}

/* As far as somebody has written it: nothing but blanks is between two words, and every word has something in it. */
static void whole(const char *path, char *text, size_t size)
{
	const char was = text[size];
	text[size] = 0;
	for (int at = 0, length = 0, end = 0;; end = at += length) {
		const demandada_kind kind = demandada_word(text, &at, &length);
		const size_t blanks = strspn(text + end, " \t\r\n\f\x1a");
		if ((size_t)(at - end) == blanks && at + length <= (int)size && (kind ? length > 0 : at == (int)size)) { if (kind) continue; break; }
		printf("%s, the first %d bytes: what is from %d on isn't a word\n", path, (int)size, end);
		wrong++;
		break;
	}
	text[size] = was;
}

static void is(const char *text, const char *kinds)
{
	static const char letters[] = ".RNDTSCO";
	char got[64] = "";
	for (int at = 0, length = 0, n = 0; n < 63; at += length, n++) {
		const demandada_kind kind = demandada_word(text, &at, &length);
		if (!kind) break;
		got[n] = letters[kind];
		got[n + 1] = 0;
	}
	if (!strcmp(got, kinds)) return;
	printf("%s\n  should be %s, and is %s\n", text, kinds, got);
	wrong++;
}

int main(int argc, char **argv)
{
	int words = 0;
	for (int i = 1; i < argc; i++) {
		char *text = read_file(argv[i]);
		const size_t size = strlen(text);
		words += like_the_translator(argv[i], text);
		for (size_t n = 0; n <= size; n += size > 9000 ? 97 : 1) whole(argv[i], text, n);
	}
	/* R is reserved, N a name, D a number, T a text, S a sign, C a comment, and O is open. */
	is("", "");
	is("while height < 10 do tap(left);", "RNSDRNSNSS");
	is("Begin END. beginning", "RRSN");
	is("a:=$1F..10 <> #13#$0A'it''s'", "NSDSDST");
	is("{ one } (* two } *) three", "CCN");
	is("{ one", "O");
	is("x (* two )", "NO");
	is("write('no end);\nx := 1", "NSONSD");
	is("a \xc3\xa9 ? b", "NSSN");
	is("10x 0A0h 1.5 $1Fg", "DDDSDDN");
	printf("%d words in %d files: %d are not as they should be\n", words, argc - 1, wrong);
	return wrong > 0;
}

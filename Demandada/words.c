/*
 * What a text in Demandada is made of, for whoever shows it while somebody writes it (see demandada.h). It is cut where scan.c cuts it, but
 * this never complains, and keeps nothing.
 */
#include "parts.h"

static bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }

static bool is_reserved(const char *name, size_t length)
{
	static const char *const words[] = {
#define X(word) #word,
		RESERVED_WORDS(X)
#undef X
	};
	for (size_t i = 0; i < sizeof words / sizeof *words; i++) {
		size_t n = 0;
		while (n < length && words[i][n] == (name[n] >= 'A' && name[n] <= 'Z' ? name[n] + 'a' - 'A' : name[n])) n++;
		if (n == length && !words[i][n]) return true;
	}
	return false;
}

/* 'It''s' and #13#10, and both after one another. NULL: there is no ' at its end, which has to be in the same line. */
static const char *end_of_text(const char *c)
{
	while (*c == '\'' || *c == '#') {
		if (*c == '#') {
			const int base = c[1] == '$' ? 16 : 10;
			for (c += base == 16 ? 2 : 1; dd_digit(*c) < base; c++) { }
			continue;
		}
		for (c++; *c != '\'' || c[1] == '\''; c++) {
			if (!*c || *c == '\n' || *c == '\r') return NULL;
			if (*c == '\'') c++;
		}
		c++;
	}
	return c;
}

static size_t sign_at(const char *c)
{
	static const char *const signs[] = {
#define X(sign, text) text,
		SIGNS(X)
#undef X
	};
	size_t longest = 0;
	for (size_t i = 0; i < sizeof signs / sizeof *signs; i++) {
		const size_t n = strlen(signs[i]);
		if (n > longest && !strncmp(c, signs[i], n)) longest = n;
	}
	/* One that isn't in the language, with all of its bytes */
	if (!longest) for (longest = 1; ((unsigned char)c[longest] & 0xC0) == 0x80; longest++) { }
	return longest;
}

demandada_kind demandada_word(const char *text, int *at, int *length)
{
	const char *c = text + *at, *end;
	demandada_kind kind;
	while (*c == ' ' || *c == '\t' || *c == '\r' || *c == '\n' || *c == '\f' || *c == 26) c++;
	*at = (int)(c - text);
	*length = 0;
	if (!*c) return DEMANDADA_NO_WORD;
	if (*c == '{' || (*c == '(' && c[1] == '*')) {
		const size_t sign = *c == '{' ? 1 : 2;
		end = strstr(c + sign, *c == '{' ? "}" : "*)");
		kind = end ? DEMANDADA_REMARK : DEMANDADA_OPEN;
		end = end ? end + sign : c + strlen(c);
	} else if (is_letter(*c)) {
		for (end = c; is_letter(*end) || is_digit(*end); end++) { }
		kind = is_reserved(c, (size_t)(end - c)) ? DEMANDADA_RESERVED : DEMANDADA_NAME;
	} else if (is_digit(*c) || *c == '$') {
		/* 10, $0A, and as the assembler has it, 0Ah */
		for (end = c + 1; *c == '$' ? dd_digit(*end) < 16 : is_letter(*end) || is_digit(*end); end++) { }
		kind = DEMANDADA_NUMBER;
	} else if (*c == '\'' || *c == '#') {
		end = end_of_text(c);
		kind = end ? DEMANDADA_TEXT : DEMANDADA_OPEN;
		if (!end) end = c + strcspn(c, "\r\n");
	} else {
		end = c + sign_at(c);
		kind = DEMANDADA_SIGN;
	}
	*length = (int)(end - c);
	return kind;
}

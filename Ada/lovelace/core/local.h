/*
 * The texts that somebody reads at the desks or in a game, in the language of whoever reads them.
 *
 *     LOCAL(COMMAND_CLOSE)                  "Close"
 *     LOCAL(MESSAGE_ROW), row               one in which something is filled in, for printf and whatever is like it
 *     LOCAL_FOR(n, MESSAGE_EVENTS), n       one that depends on a number: "%lld event", or "%lld events"
 *
 * They are in Localizable.xcstrings, at the top of the repository. hub sync writes localizable.h and localizable.c from it, and
 * POTSLOP/STRINGS.md says how a text or a language is added.
 */
#ifndef ADA_LOCAL_H
#define ADA_LOCAL_H

#include <stddef.h>

/* Each project has its own, in the folder that the compiler looks into first: [strings] in its project.toml says where. */
#include <localizable.h>

/* So that a compiler looks into the English text for what a call has to fill in: `which` parameter is the text, and `from` the first of what goes
 * into it. */
#if defined(__GNUC__)
#define LOCAL_FORMAT(which) __attribute__((format_arg(which)))
#define FILLS_IN(which, from) __attribute__((format(printf, which, from)))
#else
#define LOCAL_FORMAT(which)
#define FILLS_IN(which, from)
#endif

#define LOCAL(name) local_text(TEXT_##name)
#define LOCAL_FOR(number, name) local_text_for(number, TEXT_##name)

const char *local_text(int which, const char *english) LOCAL_FORMAT(2);
const char *local_text_for(long long number, int which, const char *one, const char *other) LOCAL_FORMAT(3) LOCAL_FORMAT(4);

/* A text in a table: {TEXT_COMMAND_CLOSE}, or {AS_IT_IS("F7")} for what is the same in every language. NULL if it is none. */
typedef struct { int which; const char *english; } local_phrase;
#define AS_IT_IS(text) -1, text
const char *local_of(local_phrase it);

/* The language: "de", or "de_DE.UTF-8" as LANG has it. NULL is what the environment says, and English is what there is if there is no other.
 * "en-XA" is for tests: English in brackets, with longer words. What has no brackets then is not from the catalog, and what doesn't fit
 * wouldn't fit in some other language either. */
void local_speak(const char *language);
const char *local_spoken(void);

/* In localizable.c: the languages beside English, until one has no name. Each text has a form for one, or NULL, and one for any other number. */
typedef struct { const char *name; const char *const (*texts)[2]; } local_language;
extern const local_language local_languages[];

#endif

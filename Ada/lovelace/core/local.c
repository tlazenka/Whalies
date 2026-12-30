/*
 * Looks up a text in the language that is spoken: see local.h.
 */
#include "local.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static const local_language *spoken;               /* NULL is English */
static bool longer;                                /* en-XA */

/* Whether the first letters of two names of languages are the same, and one of them is over with that. LANG has pt_BR, and a catalog pt-BR. */
static bool same(const char *name, const char *other, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const char a = other[i] == '_' ? '-' : other[i];
        if (tolower((unsigned char)name[i]) != tolower((unsigned char)a)) return false;
    }
    return !name[n];
}

void local_speak(const char *language)
{
    static const char *const says[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
    size_t all, first;
    spoken = NULL;
    longer = false;
    for (size_t i = 0; !language && i < sizeof says / sizeof *says; i++) {
        language = getenv(says[i]);
        if (language && !*language) language = NULL;
    }
    if (!language) return;
    all = strcspn(language, ".@");
    first = strcspn(language, "-_.@");
    longer = same("en-XA", language, all);
    /* That of the country, and if there is none, the language alone */
    for (const local_language *l = local_languages; l->name && !spoken; l++) if (same(l->name, language, all)) spoken = l;
    for (const local_language *l = local_languages; l->name && !spoken; l++) if (same(l->name, language, first)) spoken = l;
}

const char *local_spoken(void) { return spoken ? spoken->name : longer ? "en-XA" : "en"; }

/* In brackets, and with every vowel twice. What is to be filled in stays as it is. */
static const char *stretched(int which, int form, const char *english)
{
    static char *made[TEXTS + 1][2];
    char *to = made[which][form];
    if (to) return to;
    to = made[which][form] = malloc(strlen(english) * 2 + 3);
    if (!to) return english;
    *to++ = '[';
    for (const char *p = english; *p; p++) {
        if (*p == '%') {
            const size_t n = 1 + strspn(p + 1, "-+ #0123456789.$hlqzjt") + 1;
            memcpy(to, p, n);
            to += n;
            p += n - 1;
            continue;
        }
        *to++ = *p;
        if (strchr("aeiouAEIOU", *p)) *to++ = (char)tolower((unsigned char)*p);
    }
    *to++ = ']';
    *to = 0;
    return made[which][form];
}

const char *local_text(int which, const char *english)
{
    const char *here = spoken && which >= 0 ? spoken->texts[which][1] : NULL;
    return here ? here : longer && which >= 0 ? stretched(which, 1, english) : english;
}

/* Which form a number takes is this simple in English, German, Estonian and many others. French has the form for one with 0 as well, and
 * Polish has more than two: https://www.unicode.org/cldr/charts/latest/supplemental/language_plural_rules.html */
const char *local_text_for(long long number, int which, const char *one, const char *other)
{
    const int form = number != 1;
    const char *here = spoken && which >= 0 ? spoken->texts[which][form] : NULL;
    return here ? here : longer && which >= 0 ? stretched(which, form, form ? other : one) : form ? other : one;
}

const char *local_of(local_phrase it) { return it.english ? local_text(it.which, it.english) : NULL; }

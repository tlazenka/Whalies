/*
 * The translator: what is before its steps and after them (see translator.h, and ada_tree.h for the steps).
 */
#include "ada_tree.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The first complaint counts. After it the program is over for whoever reads it. */
static bool complain(translator *t, ada_place at, const char *format, va_list args)
{
	if (t->failed) return false;
	t->failed = true;
	t->wrong->at = at;
	vsnprintf(t->wrong->words, sizeof t->wrong->words, format, args);
	if (t->word_count) t->next = t->word_count - 1;
	return false;
}

bool ada_complain(translator *t, const word *at, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	complain(t, (ada_place){ at->line, at->column, at->length }, format, args);
	va_end(args);
	return false;
}

bool ada_complain_after(translator *t, const word *at, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	complain(t, (ada_place){ at->line, at->column + at->length, 1 }, format, args);
	va_end(args);
	return false;
}

/* There is room for all that so many words can make, and for what the game brings along. */
static bool make_room(translator *t)
{
	size_t n = (size_t)t->word_count + 64;
	t->tree_room = t->word_count + 64;
	t->trees = malloc(sizeof *t->trees * n);
	t->scratch = malloc(sizeof *t->scratch * n);
	for (int i = 0; t->own && i < t->own->list_count; i++) n += (size_t)t->own->lists[i].count + 1;
	if (t->own) n += (size_t)t->own->thing_count;
	t->entities = malloc(sizeof *t->entities * n);
	t->visible = malloc(sizeof *t->visible * n);
	t->types = malloc(sizeof *t->types * n);
	t->subtypes = malloc(sizeof *t->subtypes * n);
	t->values = malloc(sizeof *t->values * n);
	return t->trees && t->entities && t->visible && t->types && t->subtypes && t->values && t->scratch;
}

ada_translation *ada_translate(const char *source, ada_complaint *wrong) { return ada_translate_for(NULL, source, wrong); }

ada_translation *ada_translate_for(const ada_package *package, const char *source, ada_complaint *wrong)
{
	translator t = { .source = source, .own = package, .wrong = wrong };
	ada_translation *result = calloc(1, sizeof *result);
	*wrong = (ada_complaint){ .at = { 0, 0, 0 } };
	bool good = result && ada_scan(&t) && make_room(&t);
	if (good) {
		tree *program = ada_parse(&t);
		if (!t.failed) ada_check(&t, program);
		good = !t.failed && ada_punch(&t, program, result);
	}
	if (!good && !t.failed) snprintf(wrong->words, sizeof wrong->words, "There isn't enough memory for this program.");
	if (result) {
		result->kept[0] = t.copies;                    /* the names of the variables are in there, */
		result->kept[1] = t.values;                    /* and those of their values here */
	}
	free(t.words);
	free(t.trees);
	free(t.entities);
	free(t.visible);
	free(t.types);
	free(t.subtypes);
	free(t.scratch);
	if (good) return result;
	ada_translation_free(result);
	return NULL;
}

void ada_translation_free(ada_translation *translation)
{
	if (!translation) return;
	free(translation->cards);
	free(translation->lines);
	free(translation->variables);
	free(translation->kept[0]);
	free(translation->kept[1]);
	free(translation);
}

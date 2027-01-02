/*
 * The translator from outside (see demandada.h).
 */
#include "parts.h"

#include <stdio.h>
#include <stdlib.h>

static void free_pieces(void *piece)
{
	while (piece) {
		void *before = *(void **)piece;
		free(piece);
		piece = before;
	}
}

demandada_translation *demandada_translate(const char *name, const char *source, const demandada_library *library, demandada_complaint *wrong)
{
	translator *t = calloc(1, sizeof *t);
	demandada_translation *to = calloc(1, sizeof *to);
	*wrong = (demandada_complaint){ .at = { 0 } };
	if (t) t->routines = calloc(MOST_ROUTINES, sizeof *t->routines);
	if (!t || !to || !t->routines) {
		snprintf(wrong->words, sizeof wrong->words, "There isn't enough memory for the translator.");
		free(t);
		free(to);
		return NULL;
	}
	t->library = library;
	t->wrong = wrong;
	const bool good = dd_program(t, name, source) && dd_write(t, to);
	if (!good && !*wrong->words) snprintf(wrong->words, sizeof wrong->words, "There isn't enough memory for the translator.");
	to->kept = t->pieces;
	to->units = t->units;
	free(t->cards);
	free(t->labels);
	free(t->routines);
	free(t);
	if (good) return to;
	demandada_translation_free(to);
	return NULL;
}

void demandada_prepare(const demandada_translation *translation, pc *p)
{
	memcpy(p->store + pc_place(pc_address(PC_DATA, 0)), translation->data, (size_t)translation->data_size);
	memcpy(p->store + pc_place(pc_address(PC_TEXTS, 0)), translation->texts, (size_t)translation->text_size);
}

const char *demandada_listed(const demandada_translation *translation, const char *unit, const char *list, int which)
{
	const object *o = translation->units;
	while (o && strcmp(o->name, unit)) o = o->next;
	o = o ? o->scope->first : NULL;
	while (o && (o->kind != IS_TYPE || strcmp(o->name, list))) o = o->next;
	if (!o || o->type->form != FORM_LIST) return NULL;
	for (o = o->type->fields; o && which > 0; which--) o = o->next;
	return o ? o->name : NULL;
}

void demandada_translation_free(demandada_translation *translation)
{
	if (!translation) return;
	free(translation->cards);
	free(translation->lines);
	free(translation->data);
	free(translation->texts);
	free(translation->variables);
	free_pieces(translation->kept);
	free(translation);
}

/*
 * What can be on the stack: types, and layers of them (see engine.h).
 */
#include "inside.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

void pen_write(pen *to, const char *format, ...)
{
	bool there = to->n < to->size;
	va_list args;
	va_start(args, format);
	to->n += (size_t)vsnprintf(there ? to->text + to->n : NULL, there ? to->size - to->n : 0, format, args);
	va_end(args);
}

bool types_room(engine_program *p, int more)
{
	const int needed = (p->type_count > p->layer_count ? p->type_count : p->layer_count) + more;
	if (needed <= p->room) return true;
	engine_type *types = realloc(p->types, sizeof *types * (size_t)needed * 2);
	if (types) p->types = types;
	engine_layer *layers = realloc(p->layers, sizeof *layers * (size_t)needed * 2);
	if (layers) p->layers = layers;
	if (!types || !layers) return false;
	p->room = needed * 2;
	return true;
}

/* There are never many of them, so this can look at all. */
int type_of(engine_program *p, char letter, int of, int takes, int leaves)
{
	for (int i = 0; i < p->type_count; i++) {
		const engine_type *is = &p->types[i];
		if (is->letter == letter && is->of == of && is->takes == takes && is->leaves == leaves) return i;
	}
	p->types[p->type_count] = (engine_type){ .letter = letter, .of = of, .takes = takes, .leaves = leaves };
	return p->type_count++;
}

int type_of_closure(engine_program *p, const engine_subprogram *subprogram)
{
	return type_of(p, 'F', 0, subprogram->takes, subprogram->leaves);
}

int layer_with(engine_program *p, int under, int type)
{
	engine_layer *layers = p->layers;
	int first = layers[under].above;
	for (int i = first; i; i = layers[i].beside)
		if (layers[i].type == type) return i;
	layers[p->layer_count] = (engine_layer){ .type = type, .under = under, .height = layers[under].height + 1, .beside = first };
	return layers[under].above = p->layer_count++;
}

int layer_with_all(engine_program *p, int under, int layer)
{
	return layer ? layer_with(p, layer_with_all(p, under, p->layers[layer].under), p->layers[layer].type) : under;
}

/* ---- writing ---- */

void write_type(pen *to, const engine_program *p, int type)
{
	const engine_type *is = &p->types[type];
	switch (is->letter) {
	case 'R': pen_write(to, "^"); write_type(to, p, is->of); break;
	case 'F':
		pen_write(to, "(");
		write_layer(to, p, is->takes);
		pen_write(to, "%s->%s", is->takes ? " " : "", is->leaves ? " " : "");
		write_layer(to, p, is->leaves);
		pen_write(to, ")");
		break;
	default: pen_write(to, "%c", is->letter);
	}
}

/* From the bottom up, as they have been put there */
void write_layer(pen *to, const engine_program *p, int layer)
{
	if (!layer) return;
	write_layer(to, p, p->layers[layer].under);
	if (p->layers[layer].under) pen_write(to, " ");
	write_type(to, p, p->layers[layer].type);
}

int engine_write_layer(const engine_program *p, int layer, char *text, size_t size)
{
	pen to = { text, size, 0 };
	if (size) *text = 0;
	write_layer(&to, p, layer);
	return (int)to.n;
}

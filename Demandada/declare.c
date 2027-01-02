/*
 * The translator: what is declared (see parts.h). Types, constants, variables, subprograms, units, and the program itself.
 */
#include "parts.h"

#include <inttypes.h>
#include <stdio.h>

/* ---- names ---- */

object *dd_find_in(const scope *s, const char *name)
{
	for (object *o = s->first; o; o = o->next) if (o->name == name) return o;
	return NULL;
}

/* From the innermost scope outwards. `at_level` is where it has been found. */
object *dd_find(translator *t, const char *name, int *at_level)
{
	for (int i = t->level_count - 1; i >= 0; i--) {
		object *o = dd_find_in(t->levels[i].scope, name);
		if (!o || (o->kind == IS_VARIABLE && !o->type)) continue;             /* A variable is there once its type is known. */
		if (at_level) *at_level = i;
		return o;
	}
	for (object *unit = t->units; unit; unit = unit->next) if (unit->name == name) return unit;
	return NULL;
}

object *dd_field(const type *record, const char *name)
{
	for (object *o = record->fields; o; o = o->next) if (o->name == name) return o;
	return NULL;
}

static scope *new_scope(translator *t)
{
	scope *s = dd_keep(t, sizeof *s);
	s->last = &s->first;
	return s;
}

static void push_level(translator *t, scope *s)
{
	if (t->level_count == MOST_SCOPES) { dd_complain(t, t->word.at, "Too many things are in one another here."); return; }
	t->levels[t->level_count++] = (level){ .scope = s };
}

static object *add_object(scope *s, object *o)
{
	*s->last = o;
	s->last = &o->next;
	return o;
}

static object *new_object(translator *t, object_kind kind, const char *name, const type *is)
{
	object *o = dd_keep(t, sizeof *o);
	o->kind = kind;
	o->name = name;
	o->type = is;
	o->at = t->last.at;
	return o;
}

/* The innermost scope gets a new name: that of the word before. */
static object *declare(translator *t, object_kind kind, const char *name, const type *is)
{
	scope *s = t->levels[t->level_count - 1].scope;
	const object *before = dd_find_in(s, name);
	if (before) dd_complain(t, t->last.at, "%.60s is declared already, in line %d.", name, before->at.line);
	return add_object(s, new_object(t, kind, name, is));
}

static const char *expect_name(translator *t, const char *what)
{
	char room[64];
	if (dd_take(t, WORD_NAME)) return t->last.name;
	dd_complain(t, t->word.at, "There has to be the name of %s, and not %s.", what, dd_shown(&t->word, room));
	return dd_name(t, "?", 1);
}

/* ---- types ---- */

static type *new_type(translator *t, form form, int size)
{
	type *is = dd_keep(t, sizeof *is);
	is->form = form;
	is->size = size;
	is->host = is;
	return is;
}

/* A part of what can be counted. A number has as many bytes as it takes, and the others always have one. */
static const type *new_range(translator *t, const type *host, int64_t low, int64_t high)
{
	type *is = new_type(t, host->form, host->size);
	is->low = low;
	is->high = high;
	is->host = host;
	if (host->form == FORM_INTEGER) {
		is->size = (low >= -128 && high <= 127) || (low >= 0 && high <= 255) ? 1 : (low >= INT16_MIN && high <= INT16_MAX) || (low >= 0 && high <= UINT16_MAX) ? 2 : 4;
		is->host = low >= INT16_MIN && high <= INT16_MAX ? t->integer : low >= 0 && high <= UINT16_MAX ? t->word_type : t->longint;
	}
	return is;
}

static const type *list_type(translator *t)
{
	type *is = new_type(t, FORM_LIST, 1);
	object **last = &is->fields;
	do {
		const char *name = expect_name(t, "a value");
		object *o = declare(t, IS_CONSTANT, name, is), *value = new_object(t, IS_CONSTANT, name, is);
		o->number = value->number = is->high++;
		*last = value;
		last = &value->next;
	} while (dd_take(t, SIGN_COMMA));
	is->high--;
	if (is->high > 255) dd_complain(t, t->word.at, "A list has room for 256 names.");
	dd_expect(t, SIGN_CLOSE, " at the end of the list");
	return is;
}

/* What something can be counted with: of an array, or in a FOR. 1..9, Boolean, or a name. */
static const type *counted_type(translator *t, const char *what)
{
	const demandada_place at = t->word.at;
	const type *is = dd_type(t);
	if (!t->failed && !dd_countable(is)) dd_complain(t, at, "%s has to be something that can be counted, such as 1..9 or Boolean.", what);
	return is;
}

static const type *array_type(translator *t)
{
	type *is = new_type(t, FORM_ARRAY, 0);
	const demandada_place at = t->last.at;
	is->index = counted_type(t, "What is between the brackets");
	if (dd_take(t, SIGN_COMMA)) is->element = array_type(t);
	else {
		dd_expect(t, SIGN_CLOSE_INDEX, " after what the array is counted with");
		dd_expect(t, WORD_of, " before what is in the array");
		is->element = dd_type(t);
	}
	const int64_t size = (is->index->high - is->index->low + 1) * is->element->size;
	if (!t->failed && size > 65520) dd_complain(t, at, "This array is too large. A segment has room for 65520 bytes.");
	is->size = (int)size;
	return is;
}

static const type *record_type(translator *t)
{
	type *is = new_type(t, FORM_RECORD, 0);
	object **last = &is->fields;
	while (!t->failed && t->word.kind != WORD_end) {
		object *first = NULL;
		if (t->word.kind == WORD_case) { dd_complain(t, t->word.at, "A record with CASE in it is not in Demandada yet."); break; }
		do {
			const char *name = expect_name(t, "a field");
			if (dd_field(is, name)) dd_complain(t, t->last.at, "There is a field %.60s in this record already.", name);
			object *o = new_object(t, IS_FIELD, name, NULL);
			if (!first) first = o;
			*last = o;
			last = &o->next;
		} while (dd_take(t, SIGN_COMMA));
		dd_expect(t, SIGN_COLON, " before the type of the field");
		const type *of = dd_type(t);
		for (object *o = first; o; o = o->next) {
			o->type = of;
			o->offset = is->size;
			is->size += of->size;
		}
		if (is->size > 65520) dd_complain(t, t->last.at, "This record is too large. A segment has room for 65520 bytes.");
		if (!dd_take(t, SIGN_SEMICOLON)) break;
	}
	dd_expect(t, WORD_end, " at the end of the record");
	return is;
}

/* (a, b : Integer; var c : Byte) */
static object *read_parameters(translator *t)
{
	object *all = NULL, **last = &all;
	if (!dd_take(t, SIGN_OPEN)) return NULL;
	do {
		object *first = NULL;
		const bool by_reference = dd_take(t, WORD_var), constant = !by_reference && dd_take(t, WORD_const);
		do {
			object *o = new_object(t, IS_VARIABLE, expect_name(t, "a parameter"), t->anything);
			for (const object *other = all; other; other = other->next)
				if (other->name == o->name) dd_complain(t, t->last.at, "There is a parameter %.60s already.", o->name);
			o->given = true;
			o->by_reference = by_reference;
			if (!first) first = o;
			*last = o;
			last = &o->next;
		} while (dd_take(t, SIGN_COMMA));
		if (dd_take(t, SIGN_COLON)) {
			const type *of = t->word.kind == WORD_NAME || t->word.kind == WORD_string ? dd_type(t) : NULL;
			if (!of) { dd_complain(t, t->word.at, "The type of a parameter is a name. What has none yet can get one in TYPE."); return all; }
			for (object *o = first; o; o = o->next) {
				o->type = of;
				o->constant = constant;
				o->by_reference = by_reference || (constant && of->size > 4);
			}
		} else if (!by_reference) {
			dd_expect(t, SIGN_COLON, " before the type of the parameter");
			return all;
		}
	} while (dd_take(t, SIGN_SEMICOLON));
	dd_expect(t, SIGN_CLOSE, " after the parameters");
	return all;
}

static const type *routine_type(translator *t, bool gives)
{
	type *is = new_type(t, FORM_ROUTINE, 4);
	is->parameters = read_parameters(t);
	if (gives) {
		dd_expect(t, SIGN_COLON, " before the type of what it gives back");
		is->result = dd_type(t);
	}
	return is;
}

/* A pointer can lead to something that is only declared further on, in the same TYPE. */
typedef struct later { type *pointer; word name; struct later *next; } later;

static const type *pointer_type(translator *t)
{
	type *is = new_type(t, FORM_POINTER, 4);
	const object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, NULL) : NULL;
	if (t->word.kind == WORD_NAME && !o) {
		later *l = dd_keep(t, sizeof *l);
		*l = (later){ is, t->word, t->laters };
		t->laters = l;
		dd_next(t);
	} else is->to = dd_type(t);
	return is;
}

const type *dd_type(translator *t)
{
	char room[64];
	const demandada_place at = t->word.at;
	if (t->failed) return t->integer;
	if (++t->deep > DEEPEST) { dd_complain(t, at, "Too many types are in one another here."); return t->integer; }
	const type *is = NULL;
	dd_take(t, WORD_packed);
	if (dd_take(t, SIGN_OPEN)) is = list_type(t);
	else if (dd_take(t, SIGN_POINTS_TO)) is = pointer_type(t);
	else if (dd_take(t, WORD_array)) { dd_expect(t, SIGN_OPEN_INDEX, " after ARRAY"); is = array_type(t); }
	else if (dd_take(t, WORD_record)) is = record_type(t);
	else if (dd_take(t, WORD_procedure)) is = routine_type(t, false);
	else if (dd_take(t, WORD_function)) is = routine_type(t, true);
	else if (dd_take(t, WORD_string)) {
		is = t->string;
		if (dd_take(t, SIGN_OPEN_INDEX)) {
			const item n = dd_constant(t);
			if (!t->failed && (!n.type || n.type->form != FORM_INTEGER || n.number < 1 || n.number > 255)) dd_complain(t, n.at, "A string has room for 1 to 255 characters.");
			is = new_type(t, FORM_STRING, (int)n.number + 1);
			dd_expect(t, SIGN_CLOSE_INDEX, " after how long the string can be");
		}
	} else if (t->word.kind == WORD_set || t->word.kind == WORD_file || t->word.kind == WORD_object)
		dd_complain(t, at, "%s is not in Demandada yet.", t->word.kind == WORD_set ? "SET OF" : t->word.kind == WORD_file ? "FILE" : "OBJECT");
	else {
		const object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, NULL) : NULL;
		if (o && o->kind == IS_TYPE) { dd_next(t); is = o->type; }
		else if (t->word.kind == WORD_NAME && !o) dd_complain(t, at, "There is no type %.60s.", t->word.name);
		else if (t->word.kind != WORD_NAME && t->word.kind != WORD_NUMBER && t->word.kind != WORD_TEXT && t->word.kind != SIGN_MINUS && t->word.kind != SIGN_PLUS)
			dd_complain(t, at, "There has to be a type, and not %s.", dd_shown(&t->word, room));
		else {
			const item low = dd_counted_constant(t);
			dd_expect(t, SIGN_TO, " between the first number and the last one");
			const item high = dd_counted_constant(t);
			if (!t->failed && (!dd_countable(low.type) || low.type->host->form != high.type->host->form || (low.type->form == FORM_LIST && low.type->host != high.type->host)))
				dd_complain(t, high.at, "The first and the last of a range have to be of the same type, and it has to be possible to count them.");
			if (!t->failed && low.number > high.number) dd_complain(t, high.at, "This range ends before it begins.");
			if (!t->failed) is = new_range(t, low.type->host, low.number, high.number);
		}
	}
	t->deep--;
	return is ? is : t->integer;
}

static void read_types(translator *t)
{
	t->laters = NULL;
	while (t->word.kind == WORD_NAME) {
		const char *name = expect_name(t, "a type");
		object *o = declare(t, IS_TYPE, name, NULL);
		dd_expect(t, SIGN_EQUAL, " between the name of the type and what it is");
		o->kind = IS_LATER;                                            /* nothing can be made of itself, but for a pointer */
		o->type = dd_type(t);
		o->kind = IS_TYPE;
		if (!o->type->name) ((type *)o->type)->name = name;
		dd_expect(t, SIGN_SEMICOLON, " after the type");
	}
	for (const later *l = t->laters; l; l = l->next) {
		const object *o = dd_find(t, l->name.name, NULL);
		if (!o || o->kind != IS_TYPE) dd_complain(t, l->name.at, "There is no type %.60s.", l->name.name);
		else l->pointer->to = o->type;
	}
}

/* ---- constants with a type, and variables ---- */

static int room_in_data(translator *t, int size)
{
	if (t->word_align && size > 1 && t->data_size & 1) t->data_size++;
	const int offset = t->data_size;
	if (size > (int)sizeof t->data - offset) { dd_complain(t, t->last.at, "The data is too large. A segment has room for 65536 bytes."); return 0; }
	t->data_size += size;
	return offset;
}

static void put_data(translator *t, int offset, int size, int64_t n) { for (int i = 0; i < size; i++) t->data[offset + i] = (uint8_t)((uint64_t)n >> 8 * i); }

/* What a constant with a type is: a value, or as many as there are in it, in brackets */
static void read_data(translator *t, const type *is, int offset)
{
	char room[64];
	if (t->failed) return;
	switch (is->form) {
	case FORM_ARRAY: {
		const int64_t count = is->index->high - is->index->low + 1;
		if (is->element->form == FORM_CHAR && t->word.kind == WORD_TEXT) {
			if (t->word.length != count) dd_complain(t, t->word.at, "This text has %d characters, and the array %d.", t->word.length, (int)count);
			else memcpy(t->data + offset, t->word.text, (size_t)count);
			dd_next(t);
			return;
		}
		dd_expect(t, SIGN_OPEN, " before what is in the array");
		for (int64_t i = 0; i < count && !t->failed; i++) {
			if (i) dd_expect(t, SIGN_COMMA, " between two of what is in the array");
			read_data(t, is->element, offset + (int)i * is->element->size);
		}
		if (!t->failed && t->word.kind == SIGN_COMMA) dd_complain(t, t->word.at, "There is more here than goes into the array. It has room for %d.", (int)count);
		dd_expect(t, SIGN_CLOSE, " after what is in the array");
		return;
	}
	case FORM_RECORD:
		dd_expect(t, SIGN_OPEN, " before what is in the record");
		do {
			const char *name = expect_name(t, "a field");
			const object *field = dd_field(is, name);
			if (!field) { dd_complain(t, t->last.at, "There is no field %.60s in this record.", name); return; }
			dd_expect(t, SIGN_COLON, " after the name of the field");
			read_data(t, field->type, offset + field->offset);
		} while (dd_take(t, SIGN_SEMICOLON) && t->word.kind != SIGN_CLOSE);
		dd_expect(t, SIGN_CLOSE, " after what is in the record");
		return;
	case FORM_STRING: {
		const item i = dd_constant(t);
		if (t->failed) return;
		if (i.kind != ITEM_TEXT || i.length >= is->size) { dd_complain(t, i.at, "There has to be a text here, with at most %d characters.", is->size - 1); return; }
		t->data[offset] = (uint8_t)i.length;
		memcpy(t->data + offset + 1, i.text, (size_t)i.length);
		return;
	}
	case FORM_POINTER:
		if (dd_take(t, WORD_nil)) return;
		dd_complain(t, t->word.at, "A constant pointer can only be NIL here, and not %s.", dd_shown(&t->word, room));
		return;
	case FORM_ROUTINE: dd_complain(t, t->word.at, "A constant subprogram is not in Demandada yet."); return;
	default: {
		const item i = dd_constant(t);
		put_data(t, offset, is->size, dd_number_of(t, &i, is));
	}
	}
}

static void read_constants(translator *t)
{
	while (t->word.kind == WORD_NAME) {
		const char *name = expect_name(t, "a constant");
		if (dd_take(t, SIGN_COLON)) {
			object *o = declare(t, IS_VARIABLE, name, NULL);
			o->type = dd_type(t);
			o->global = true;
			o->offset = room_in_data(t, o->type->size);
			dd_expect(t, SIGN_EQUAL, " before what the constant is");
			read_data(t, o->type, o->offset);
		} else {
			dd_expect(t, SIGN_EQUAL, " between the name of the constant and what it is");
			const item i = dd_constant(t);
			object *o = declare(t, IS_CONSTANT, name, i.type);
			o->number = i.number;
			o->text = i.kind == ITEM_TEXT ? i.text : NULL;
			o->length = i.length;
		}
		dd_expect(t, SIGN_SEMICOLON, " after the constant");
	}
}

/* So many bytes below the frame, for a variable or for something in between. The result is where they are. */
int dd_room_in_frame(translator *t, int size)
{
	t->frame += size;
	if ((t->word_align || size == 2 || size == 4) && t->frame & 1) t->frame++;
	if (t->frame > PC_STACK_SIZE) dd_complain(t, t->last.at, "The stack has room for %d bytes, and this takes more.", PC_STACK_SIZE);
	if (t->frame > t->deepest_frame) t->deepest_frame = t->frame;
	return -t->frame;
}

/* x : Byte absolute y; */
static void read_absolute(translator *t, object *first)
{
	const char *name = expect_name(t, "a variable");
	const object *o = dd_find(t, name, NULL);
	for (const object *v = first; v; v = v->next) if (v == o) o = NULL;              /* not itself */
	if (!o || o->kind != IS_VARIABLE || o->by_reference) { dd_complain(t, t->last.at, "There is no variable %.60s that this can be at the same place as.", name); return; }
	for (object *v = first; v; v = v->next) {
		v->global = o->global;
		v->offset = o->offset;
	}
}

static void read_variables(translator *t)
{
	const char *absolute = dd_name(t, "absolute", 8);
	while (t->word.kind == WORD_NAME) {
		object *first = NULL;
		do {
			object *o = declare(t, IS_VARIABLE, expect_name(t, "a variable"), NULL);
			if (!first) first = o;
		} while (dd_take(t, SIGN_COMMA));
		dd_expect(t, SIGN_COLON, " before the type of the variable");
		const type *is = dd_type(t);
		for (object *o = first; o; o = o->next) o->type = is;
		if (t->word.kind == WORD_NAME && t->word.name == absolute) {
			dd_next(t);
			read_absolute(t, first);
		} else
			for (object *o = first; o; o = o->next) {
				o->global = !t->routine;
				o->offset = o->global ? room_in_data(t, is->size) : dd_room_in_frame(t, is->size);
			}
		dd_expect(t, SIGN_SEMICOLON, " after the variable");
	}
}

/* ---- subprograms ---- */

static routine *new_routine(translator *t, const char *name)
{
	if (t->routine_count == MOST_ROUTINES) { dd_complain(t, t->last.at, "There are too many subprograms. There is room for %d.", MOST_ROUTINES); return t->routines; }
	routine *r = &t->routines[t->routine_count++];
	*r = (routine){ .name = name, .at = t->last.at };
	return r;
}

/* A parameter that is larger than four bytes is only given as an address. Whoever gets it makes a copy. */
static bool is_copied(const object *o) { return !o->by_reference && (o->type->form == FORM_STRING || (o->type->form >= FORM_ARRAY && o->type->form <= FORM_RECORD && o->type->size != 1 && o->type->size != 2 && o->type->size != 4)); }
static int given_size(const object *o) { return o->by_reference || is_copied(o) || o->type->size > 2 ? 4 : 2; }

/* The last one has been pushed last, so it is the lowest. Below it are the address to return to and the frame of whoever has called. What
 * answers to an interrupt finds the registers there. */
static void place_parameters(object *is)
{
	int above = is->answers_interrupts ? 0 : 6;
	is->given_size = is->gives_string ? 4 : 0;
	for (object *o = is->parameters; o; o = o->next) is->given_size += given_size(o);
	above += is->given_size - (is->gives_string ? 4 : 0);
	for (object *o = is->parameters; o; o = o->next) o->offset = above -= given_size(o);
}

/* Into a scope of their own go the parameters, and a copy for each that needs one. */
static void declare_parameters(translator *t, object *is)
{
	for (const object *o = is->parameters; o; o = o->next) {
		t->last.at = o->at;
		object *own = declare(t, IS_VARIABLE, o->name, o->type);
		own->given = true;
		own->by_reference = o->by_reference || (is->in_assembler && is_copied(o));
		own->offset = o->offset;
		if (is->in_assembler || !is_copied(o)) continue;
		own->copied = dd_keep(t, sizeof *own);
		*own->copied = *o;
		own->offset = dd_room_in_frame(t, o->type->size);
	}
}

static void copy_parameters(translator *t, const scope *own)
{
	for (const object *o = own->first; o; o = o->next) {
		if (!o->copied) continue;
		dd_put_number(t, CARD_LOCAL_ADDRESS, o->offset);
		if (o->type->form == FORM_STRING) dd_put(t, CARD_PUSH_LONG);
		dd_put_number(t, CARD_LOCAL_ADDRESS, o->copied->offset);
		dd_put(t, CARD_LOAD_POINTER);
		if (o->type->form != FORM_STRING) { dd_put_number(t, CARD_COPY_BLOCK, o->type->size); continue; }
		dd_put(t, CARD_PUSH_LONG);
		dd_put_number(t, CARD_LOAD_LITERAL, o->type->size - 1);
		dd_put(t, CARD_PUSH_WORD);
		dd_call_system(t, "copytext");
	}
}

static const char *const saved[] = { "ax", "bx", "cx", "dx", "si", "di", "ds", "es", "bp" };
enum { SAVED = sizeof saved / sizeof *saved };

/* Like: mov sp, bp. The result is the number of that card, for what is only known at the end. */
static int begin_frame(translator *t, const object *is)
{
	if (is && is->answers_interrupts) {
		for (int i = 0; i < SAVED; i++) dd_instruct(t, "push %s", saved[i]);
		dd_instruct(t, "mov bp, sp");
		dd_instruct(t, "sub sp, 0");
		const int at = t->card_count - 1;
		dd_instruct(t, "mov ax, %d", PC_DATA);
		dd_instruct(t, "mov ds, ax");
		return at;
	}
	dd_put(t, CARD_ENTER);
	return t->card_count - 1;
}

static void set_frame(translator *t, int at, int size)
{
	if (t->failed) return;
	card *c = &t->cards[at];
	size += size & 1;
	if (c->kind == CARD_ENTER) { c->first = size; return; }
	char *text = dd_keep(t, 32);
	snprintf(text, 32, "sub sp, %d", size);
	c->text = text;
}

/* A number that comes from somewhere else, such as a register, gets to be one of this type. */
static void fit(translator *t, const type *is)
{
	if (is->form == FORM_TRUTH) {
		dd_put_number(t, CARD_LOAD_LITERAL, 0);
		dd_put(t, CARD_NOT_EQUALS_INTEGER);
	} else if (is->form != FORM_POINTER) {
		const int64_t many = INT64_C(1) << 8 * is->size;
		const bool less = is->low < 0;
		dd_put_range(t, CARD_WRAP, less ? -many / 2 : 0, less ? many / 2 - 1 : many - 1);
	}
}

static void end_frame(translator *t, const object *is)
{
	if (is->answers_interrupts) {
		dd_instruct(t, "mov sp, bp");
		for (int i = SAVED - 1; i >= 0; i--) dd_instruct(t, "pop %s", saved[i]);
		dd_instruct(t, "iret");
	} else {
		if (is->gives_string) { /* It is where it should be already. */ }
		else if (is->type && is->in_assembler) {
			/* A function of the assembler leaves what it gives in AL, in AX, or in DX and AX. */
			dd_put_number(t, CARD_LOAD_REGISTER, PC_AX);
			if (is->type->size == 4) {
				dd_put_number(t, CARD_LOAD_REGISTER, PC_DX);
				dd_put_number(t, CARD_LOAD_LITERAL, 16);
				dd_put(t, CARD_SHIFT_LEFT);
				dd_put(t, CARD_OR_BITS);
			}
			if (is->type->form == FORM_TRUTH) dd_put_range(t, CARD_WRAP, 0, 255);
			fit(t, is->type);
		} else if (is->type) {
			item result = { .kind = ITEM_PLACE, .type = is->type, .base = AT_FRAME, .offset = is->result->offset };
			dd_load(t, &result);
		}
		dd_put_number(t, CARD_LEAVE, is->given_size);
	}
	dd_put(t, CARD_RETURN);
}

static void read_block(translator *t);

/* The declarations of a subprogram, and its statements. After the END of it there is a semicolon, or a point if it is the beginning of a unit. */
/* From here on the cards are those of this subprogram. */
static void begin_cards(translator *t, const object *is)
{
	routine *r = &t->routines[is->which];
	r->first = t->card_count;
	r->first_label = t->label_count;
	r->leaves = !is->type || is->gives_string ? 0 : is->type->form == FORM_TRUTH ? 'T' : 'N';
	t->reached = true;
	t->height = 0;
	t->at = is->at;
}

/* EXTERNAL 'LIBRARY' or EXTERNAL 'LIBRARY' NAME 'OTHER': it only hands on what it has been given, a number for each, or the address where
 * it is. For a string that it gives back the address comes first. */
static void read_outside(translator *t, object *is)
{
	const demandada_place at = t->word.at, begins = t->at;
	const char *library = NULL, *name = is->name;
	routine *r = &t->routines[is->which];
	int given = 0;
	if (!dd_expect(t, WORD_TEXT, " with the name of the library")) return;
	library = dd_name(t, t->last.text, (size_t)t->last.length);
	if (t->word.kind == WORD_NAME && !strcmp(t->word.name, "name")) {
		dd_next(t);
		if (!dd_expect(t, WORD_TEXT, " with its name in the library")) return;
		name = dd_name(t, t->last.text, (size_t)t->last.length);
	}
	const int which = t->library->outside ? t->library->outside(t->library->context, library, name) : -1;
	if (which < 0) { dd_complain(t, at, "There is no %.60s in a library %.60s here.", name, library); return; }

	begin_cards(t, is);
	dd_put_number(t, CARD_ENTER, 0);
	if (is->gives_string) {
		dd_put_number(t, CARD_LOCAL_ADDRESS, 6 + is->given_size - 4);
		dd_put(t, CARD_LOAD_POINTER);
		dd_put_number(t, CARD_TELL, given++);
	}
	for (const object *o = is->parameters; o; o = o->next) {
		if (o->by_reference || is_copied(o)) {
			dd_put_number(t, CARD_LOCAL_ADDRESS, o->offset);
			dd_put(t, CARD_LOAD_POINTER);
		} else {
			item value = { .kind = ITEM_PLACE, .type = o->type, .base = AT_FRAME, .offset = o->offset, .at = o->at };
			dd_load(t, &value);
			if (o->type->form == FORM_TRUTH) dd_put(t, CARD_TRUTH_NUMBER);
		}
		dd_put_number(t, CARD_TELL, given++);
	}
	dd_put_number(t, CARD_ASK, which);
	if (!r->leaves) dd_put(t, CARD_POP_STACK);
	else fit(t, is->type);
	dd_put_number(t, CARD_LEAVE, is->given_size);
	dd_put(t, CARD_RETURN);
	r->last = t->card_count;
	r->last_label = t->label_count;
	t->at = begins;
	is->there = true;
}

static void read_body(translator *t, object *is, word_kind after)
{
	routine *r = &t->routines[is->which];
	scope *own = new_scope(t);
	object *outer = t->routine;
	const demandada_place begins = t->at;
	push_level(t, own);
	t->routine = is;
	t->frame = t->deepest_frame = 0;
	if (is->gives_string || (is->type && !is->in_assembler)) {
		is->result = new_object(t, IS_VARIABLE, is->name, is->type);
		is->result->by_reference = is->gives_string;
		is->result->offset = is->gives_string ? 6 + is->given_size - 4 : dd_room_in_frame(t, is->type->size);
	}
	declare_parameters(t, is);
	read_block(t);

	const word begin = t->word;
	begin_cards(t, is);
	t->way_out = dd_label(t, "done");
	const int frame = begin_frame(t, is);
	copy_parameters(t, own);
	if (is->in_assembler) {
		dd_expect(t, WORD_asm, ", as this is a subprogram for the ASSEMBLER");
		dd_assemble(t);
	} else {
		dd_expect(t, WORD_begin, " before the statements of the subprogram");
		dd_statements(t, WORD_end);
	}
	t->at = t->last.at;
	dd_place_label(t, t->way_out);
	end_frame(t, is);
	if (!t->failed && t->word.kind != after) dd_expect(t, after, " after this END");
	set_frame(t, frame, t->deepest_frame);
	r->last = t->card_count;
	r->last_label = t->label_count;
	if (!t->failed && t->height != (r->leaves != 0)) dd_complain(t, begin.at, "Something is left on the stack at the end of this subprogram. That is a mistake of the translator.");
	t->routine = outer;
	t->level_count--;
	t->at = begins;
	is->there = true;
	if (after == SIGN_SEMICOLON) dd_next(t);
}

/* How many parameters there are, and of which types */
static bool same_parameters(const object *a, const object *b)
{
	for (; a && b; a = a->next, b = b->next) if (a->type != b->type || a->by_reference != b->by_reference || a->name != b->name) return false;
	return !a && !b;
}

static void read_routine(translator *t, bool gives, bool only_named)
{
	static const char *const directives[] = { "forward", "far", "near", "assembler", "interrupt", "external", "inline" };
	const char *name = expect_name(t, gives ? "a function" : "a procedure");
	const word at = t->last;
	object *is = dd_find_in(t->levels[t->level_count - 1].scope, name);
	if (!is && t->unit && !only_named) is = dd_find_in(t->levels[t->level_count - 2].scope, name);       /* in the INTERFACE */
	const bool again = is && is->kind == IS_ROUTINE && !is->there && !only_named;
	if (t->routine) { dd_complain(t, at.at, "A subprogram inside of another one is not in Demandada yet."); return; }
	if (is && is->kind == IS_ROUTINE && is->there) { dd_complain(t, at.at, "%.60s is declared already, in line %d.", name, is->at.line); return; }
	if (!again) {
		char whole[200];
		t->last = at;
		is = declare(t, IS_ROUTINE, name, NULL);
		snprintf(whole, sizeof whole, "%s%s%s", t->unit ? t->unit : "", t->unit ? "." : "", name);
		is->which = (int)(new_routine(t, dd_name(t, whole, strlen(whole))) - t->routines);
	}
	is->at = t->routines[is->which].at = at.at;
	if (!again || t->word.kind == SIGN_OPEN || t->word.kind == SIGN_COLON) {
		object *parameters = read_parameters(t);
		const type *result = gives && dd_expect(t, SIGN_COLON, " before the type of what it gives back") ? dd_type(t) : NULL;
		if (again && !t->failed && (!same_parameters(is->parameters, parameters) || is->type != result))
			dd_complain(t, at.at, "%.60s has other parameters here than where it has been declared before.", name);
		if (!t->failed && result && result->form != FORM_POINTER && result->form != FORM_STRING && !dd_countable(result))
			dd_complain(t, t->last.at, "A function gives back something that can be counted, a pointer, or a string.");
		is->parameters = parameters;
		is->type = result;
		is->gives_string = result && result->form == FORM_STRING;
	}
	dd_expect(t, SIGN_SEMICOLON, " after the head of the subprogram");
	bool later = only_named;
	while (t->word.kind == WORD_NAME || t->word.kind == WORD_inline) {
		int which = 0;
		while (which < 7 && strcmp(t->word.kind == WORD_inline ? "inline" : t->word.name, directives[which])) which++;
		if (which == 7) break;
		if (which == 6) { dd_complain(t, t->word.at, "A subprogram that is INLINE is not in Demandada."); return; }
		if (which == 5) {
			dd_next(t);
			place_parameters(is);
			read_outside(t, is);
			dd_expect(t, SIGN_SEMICOLON, " after the name");
			return;
		}
		if (which == 0) later = true;
		if (which == 3) is->in_assembler = true;
		if (which == 4) is->answers_interrupts = true;
		dd_next(t);
		dd_expect(t, SIGN_SEMICOLON, " after this word");
	}
	place_parameters(is);
	if (!later) read_body(t, is, SIGN_SEMICOLON);
}

/* Each name that has been declared has to have a body in the end. */
static void check_routines(translator *t, const scope *s)
{
	for (const object *o = s->first; o; o = o->next)
		if (o->kind == IS_ROUTINE && !o->there) dd_complain(t, o->at, "%.60s has been declared, and there is nothing that it does.", o->name);
}

/* ---- blocks ---- */

/* Declarations, in any order */
static void read_declarations(translator *t, bool only_named)
{
	while (!t->failed) {
		if (dd_take(t, WORD_const)) read_constants(t);
		else if (dd_take(t, WORD_type)) read_types(t);
		else if (dd_take(t, WORD_var)) read_variables(t);
		else if (dd_take(t, WORD_procedure)) read_routine(t, false, only_named);
		else if (dd_take(t, WORD_function)) read_routine(t, true, only_named);
		else if (t->word.kind == WORD_label) dd_complain(t, t->word.at, "LABEL and GOTO are not in Demandada.");
		else return;
	}
}

static void read_block(translator *t) { read_declarations(t, false); }

/* ---- units ---- */

static object *read_unit(translator *t, const char *name, demandada_place at);

/* uses a, b; Each of them is read once, and what it has is in a scope of its own, outside of that of whoever uses it. */
static void read_uses(translator *t)
{
	do {
		const char *name = expect_name(t, "a unit");
		const object *unit = read_unit(t, name, t->last.at);
		if (t->failed) return;
		push_level(t, unit->scope);
	} while (dd_take(t, SIGN_COMMA));
	dd_expect(t, SIGN_SEMICOLON, " after the units");
}

/* What a unit does at the beginning is a subprogram that the program itself calls first. */
static void read_beginning(translator *t, object *unit)
{
	char whole[100];
	object *is = new_object(t, IS_ROUTINE, unit->name, NULL);
	snprintf(whole, sizeof whole, "%s.begin", unit->name);
	is->which = (int)(new_routine(t, dd_name(t, whole, strlen(whole))) - t->routines);
	is->at = t->word.at;
	read_body(t, is, SIGN_POINT);
	unit->which = is->which;
}

/* Where the translator was before it went into another file */
typedef struct {
	int file, level_count;
	word word, last;
	level levels[MOST_SCOPES];
	const char *unit;
	bool far_calls, range_checks, overflow_checks, word_align;
} way_back;

/* The translator goes into another file, and comes back to where it was. */
static object *read_unit(translator *t, const char *name, demandada_place at)
{
	for (object *unit = t->units; unit; unit = unit->next) {
		if (unit->name != name) continue;
		if (!unit->there) dd_complain(t, at, "%.60s is used by a unit that it uses itself.", name);
		return unit;
	}
	const char *text = t->library->find(t->library->context, name);
	object *unit = new_object(t, IS_UNIT, name, NULL);
	if (!text) { dd_complain(t, at, "There is no unit %.60s.", name); return unit; }
	if (t->file_count == MOST_FILES) { dd_complain(t, at, "There are too many units."); return unit; }

	way_back *before = dd_keep(t, sizeof *before);
	*before = (way_back){ .file = t->file, .level_count = t->level_count, .word = t->word, .last = t->last, .unit = t->unit, .far_calls = t->far_calls,
	                      .range_checks = t->range_checks, .overflow_checks = t->overflow_checks, .word_align = t->word_align };
	memcpy(before->levels, t->levels, sizeof before->levels);

	object **last = &t->units;
	while (*last) last = &(*last)->next;
	*last = unit;
	unit->scope = new_scope(t);
	scope *inside = new_scope(t);
	t->level_count = t->system ? 2 : 1;                            /* what is built in, and SYSTEM, unless this is that */
	if (!t->system) t->system = unit->scope;
	t->unit = name;
	t->range_checks = t->overflow_checks = t->far_calls = false;
	t->word_align = true;
	dd_open(t, name, text);
	dd_next(t);
	dd_expect(t, WORD_unit, " at the beginning of a unit");
	if (expect_name(t, "the unit") != name) dd_complain(t, t->last.at, "This is the unit %.60s, and its name has to be that.", name);
	dd_expect(t, SIGN_SEMICOLON, " after the name of the unit");
	dd_expect(t, WORD_interface, " before what the unit has to offer");
	if (dd_take(t, WORD_uses)) read_uses(t);
	push_level(t, unit->scope);
	read_declarations(t, true);
	dd_expect(t, WORD_implementation, " before what the unit does");
	if (dd_take(t, WORD_uses)) {
		t->level_count--;
		read_uses(t);
		push_level(t, unit->scope);
	}
	push_level(t, inside);
	read_declarations(t, false);
	check_routines(t, unit->scope);
	check_routines(t, inside);
	if (t->word.kind == WORD_begin) read_beginning(t, unit);
	else dd_expect(t, WORD_end, " at the end of the unit");
	if (!t->failed && t->word.kind != SIGN_POINT) dd_expect(t, SIGN_POINT, " at the very end of the unit");
	unit->there = true;
	if (t->failed) return unit;

	t->file = before->file;
	t->word = before->word;
	t->last = before->last;
	t->level_count = before->level_count;
	memcpy(t->levels, before->levels, sizeof t->levels);
	t->unit = before->unit;
	t->far_calls = before->far_calls;
	t->range_checks = before->range_checks;
	t->overflow_checks = before->overflow_checks;
	t->word_align = before->word_align;
	return unit;
}

/* ---- the program ---- */

static const type *predefined(translator *t, const char *name, form form, int size, int64_t low, int64_t high)
{
	type *is = new_type(t, form, size);
	is->name = dd_name(t, name, strlen(name));
	is->low = low;
	is->high = high;
	t->last.at = (demandada_place){ 0 };
	declare(t, IS_TYPE, is->name, is);
	return is;
}

static void predefined_number(translator *t, const char *name, const type *is, int64_t n) { declare(t, IS_CONSTANT, dd_name(t, name, strlen(name)), is)->number = n; }

static void predefine(translator *t)
{
	static const char *const names[] = {
#define X(name) #name,
		BUILT_INS(X)
#undef X
	};
	push_level(t, new_scope(t));
	t->shortint = predefined(t, "shortint", FORM_INTEGER, 1, -128, 127);
	t->byte = predefined(t, "byte", FORM_INTEGER, 1, 0, 255);
	t->integer = predefined(t, "integer", FORM_INTEGER, 2, INT16_MIN, INT16_MAX);
	t->word_type = predefined(t, "word", FORM_INTEGER, 2, 0, UINT16_MAX);
	t->longint = predefined(t, "longint", FORM_INTEGER, 4, INT32_MIN, INT32_MAX);
	t->boolean = predefined(t, "boolean", FORM_TRUTH, 1, 0, 1);
	t->character = predefined(t, "char", FORM_CHAR, 1, 0, 255);
	t->pointer = predefined(t, "pointer", FORM_POINTER, 4, 0, 0);
	t->string = new_type(t, FORM_STRING, 256);
	((type *)t->string)->name = "string";
	t->anything = new_type(t, FORM_ANYTHING, 0);
	predefined_number(t, "false", t->boolean, 0);
	predefined_number(t, "true", t->boolean, 1);
	predefined_number(t, "maxint", t->integer, INT16_MAX);
	predefined_number(t, "maxlongint", t->longint, INT32_MAX);
	for (int i = 0; i < BUILT_IN_COUNT; i++) declare(t, IS_BUILT_IN, dd_name(t, names[i], strlen(names[i])), NULL)->number = i;
}

bool dd_program(translator *t, const char *name, const char *text)
{
	t->word_align = true;
	t->leave = t->go_on = -1;
	dd_open(t, name, text);
	new_routine(t, "program");
	predefine(t);
	read_unit(t, dd_name(t, "system", 6), (demandada_place){ 0 });
	if (t->failed) return false;
	push_level(t, t->system);

	t->file = 0;
	t->word_align = true;
	dd_next(t);
	if (dd_take(t, WORD_program)) {
		t->program = expect_name(t, "the program");
		if (dd_take(t, SIGN_OPEN)) {
			do expect_name(t, "a file"); while (dd_take(t, SIGN_COMMA));
			dd_expect(t, SIGN_CLOSE, " after the files");
		}
		dd_expect(t, SIGN_SEMICOLON, " after the name of the program");
	}
	if (dd_take(t, WORD_uses)) read_uses(t);
	scope *own = new_scope(t);
	push_level(t, own);
	read_declarations(t, false);
	check_routines(t, own);

	routine *r = t->routines;
	t->at = t->word.at;
	r->at = t->word.at;
	r->first = t->card_count;
	r->first_label = t->label_count;
	t->reached = true;
	t->height = t->frame = t->deepest_frame = 0;
	t->way_out = dd_label(t, "done");
	const int frame = begin_frame(t, NULL);
	for (const object *unit = t->units; unit; unit = unit->next) if (unit->which) dd_put_number(t, CARD_CALL, unit->which);
	dd_expect(t, WORD_begin, " before the statements of the program");
	dd_statements(t, WORD_end);
	t->at = t->last.at;
	dd_place_label(t, t->way_out);
	set_frame(t, frame, t->deepest_frame);
	r->last = t->card_count;
	r->last_label = t->label_count;
	if (!t->failed && t->word.kind != SIGN_POINT) dd_expect(t, SIGN_POINT, " at the very end of the program");
	return !t->failed;
}

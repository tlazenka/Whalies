/*
 * The translator, third step: finds out what the names in a program stand for and which types its values have, and refuses what the Ada
 * Reference Manual refuses (see ada_tree.h). The numbers in the comments are those of its clauses.
 *
 * Of every value it also finds the numbers between which it is, so that ada_punch.c knows where nothing can go wrong. Whether a variable
 * has a value when it is read is found out there as well.
 */
#include "ada_tree.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- what there is without declaring it: package Standard, and the two that a program can have with `with` ---- */

static const char *const truths[] = { "False", "True" }, *const sides[] = { "Left", "Right" };

/* What a package is called, or NULL if this program can't have it */
static const char *package_name(const translator *t, int package)
{
	return package == TEXT_IO ? "Ada.Text_IO" : package == OWN ? t->own ? t->own->name : NULL : t->own ? NULL : "Whaley";
}

static bool not_here(translator *t, const word *at)
{
	return ada_complain(t, at, "This package is not in this part of Ada. %.70s and Ada.Text_IO are.", package_name(t, t->own ? OWN : WHALEY));
}

enum { INTEGER, NATURAL, POSITIVE, BOOLEAN, SIDE, SUBTYPES };

static entity *add(translator *t, entity is)
{
	entity *e = &t->entities[t->entity_count++];
	*e = is;
	return e;
}

/* A type by its name: Integer and those like it, or a list of the game's own */
static const ada_subtype *subtype_called(const translator *t, const char *name)
{
	for (int i = 0; i < t->subtype_count; i++)
		if (name && ada_same(t->subtypes[i].name, name)) return &t->subtypes[i];
	return NULL;
}

/* What the game brings along: 8.4, as if the program had it with `with`. A type that there isn't is a mistake of the game's, and then that
 * one is missing. */
static void bring(translator *t)
{
	for (int i = 0; i < t->own->list_count; i++) {
		const ada_list *list = &t->own->lists[i];
		ada_type *type = &t->types[t->type_count++];
		*type = (ada_type){ TYPE_LIST, list->name, 0, list->count - 1, list->values, OWN };
		const ada_subtype all = t->subtypes[t->subtype_count++] = (ada_subtype){ type, 0, list->count - 1, list->name, true };
		add(t, (entity){ .kind = IS_TYPE, .name = list->name, .package = OWN, .subtype = all });
		for (int n = 0; n < list->count; n++) add(t, (entity){ .kind = IS_VALUE, .name = list->values[n], .package = OWN, .subtype = all, .value = n });
	}
	for (int i = 0; i < t->own->thing_count; i++) {
		const ada_thing *thing = &t->own->things[i];
		const ada_subtype *type = subtype_called(t, thing->type);
		if (!type && (thing->asks || thing->type)) continue;
		add(t, (entity){ .kind = thing->asks ? IS_FUNCTION : IS_PROCEDURE, .name = thing->name, .package = OWN, .takes = type ? thing->takes : NULL,
		                 .subtype = type ? *type : (ada_subtype){ .type = NULL }, .card = thing->asks ? CARD_ASK : CARD_TELL, .value = thing->number });
	}
}

static void begin(translator *t)
{
	static const struct { entity_kind kind; const char *name; int package, subtype, value; const char *takes; } given[] = {
		{ IS_TYPE, "Integer", 0, INTEGER, 0, NULL }, { IS_TYPE, "Natural", 0, NATURAL, 0, NULL },
		{ IS_TYPE, "Positive", 0, POSITIVE, 0, NULL }, { IS_TYPE, "Boolean", 0, BOOLEAN, 0, NULL },
		{ IS_VALUE, "False", 0, BOOLEAN, 0, NULL }, { IS_VALUE, "True", 0, BOOLEAN, 1, NULL },
		{ IS_EXCEPTION, "Constraint_Error", 0, 0, RAISED_CONSTRAINT_ERROR, NULL },
		{ IS_EXCEPTION, "Program_Error", 0, 0, RAISED_PROGRAM_ERROR, NULL },
		{ IS_EXCEPTION, "Storage_Error", 0, 0, RAISED_STORAGE_ERROR, NULL },
		{ IS_TYPE, "Side", WHALEY, SIDE, 0, NULL }, { IS_VALUE, "Left", WHALEY, SIDE, 0, NULL }, { IS_VALUE, "Right", WHALEY, SIDE, 1, NULL },
		{ IS_PROCEDURE, "Tap", WHALEY, SIDE, CARD_TAP, "Where" }, { IS_PROCEDURE, "Wait", WHALEY, NATURAL, CARD_WAIT, "Ticks" },
		{ IS_FUNCTION, "Across", WHALEY, NATURAL, CARD_ACROSS, NULL }, { IS_FUNCTION, "Height", WHALEY, NATURAL, CARD_HEIGHT, NULL },
		{ IS_FUNCTION, "Coins", WHALEY, NATURAL, CARD_COINS, NULL }, { IS_EXCEPTION, "Burnt", WHALEY, 0, RAISED_BURNT, NULL },
		{ IS_PROCEDURE, "Put", TEXT_IO, -1, CARD_PUT_TEXT, "Item" }, { IS_PROCEDURE, "Put_Line", TEXT_IO, -1, CARD_NEW_LINE, "Item" },
		{ IS_PROCEDURE, "New_Line", TEXT_IO, -1, CARD_NEW_LINE, NULL },
	};
	ada_type *type = t->types;
	type[0] = (ada_type){ TYPE_NUMBER, "a number", INT64_MIN, INT64_MAX, NULL, 0 };
	type[1] = (ada_type){ TYPE_INTEGER, "Integer", INT32_MIN, INT32_MAX, NULL, 0 };
	type[2] = (ada_type){ TYPE_TRUTH, "Boolean", 0, 1, truths, 0 };
	type[3] = (ada_type){ TYPE_LIST, "Side", 0, 1, sides, WHALEY };
	t->type_count = 4;
	t->number = &type[0];
	t->integer = &type[1];
	t->truth = &type[2];
	ada_subtype *subtype = t->subtypes;
	subtype[INTEGER] = (ada_subtype){ t->integer, INT32_MIN, INT32_MAX, "Integer", true };
	subtype[NATURAL] = (ada_subtype){ t->integer, 0, INT32_MAX, "Natural", true };
	subtype[POSITIVE] = (ada_subtype){ t->integer, 1, INT32_MAX, "Positive", true };
	subtype[BOOLEAN] = (ada_subtype){ t->truth, 0, 1, "Boolean", true };
	subtype[SIDE] = (ada_subtype){ &type[3], 0, 1, "Side", true };
	t->subtype_count = SUBTYPES;
	for (size_t i = 0; i < sizeof given / sizeof *given; i++) {
		if (given[i].package == WHALEY && t->own) continue;
		entity *e = add(t, (entity){ .kind = given[i].kind, .name = given[i].name, .package = given[i].package, .takes = given[i].takes });
		if (e->kind == IS_EXCEPTION) e->raised = given[i].value;
		else if (given[i].subtype >= 0) e->subtype = subtype[given[i].subtype];
		if (e->kind == IS_VALUE) e->value = given[i].value;
		if (e->kind == IS_FUNCTION || e->kind == IS_PROCEDURE) e->card = (engine_kind)given[i].value;
		if (!e->package) t->visible[t->visible_count++] = e;
	}
	if (t->own) bring(t);
	t->given = t->entity_count;
}

/* ---- names: 8.3 and 8.4 ---- */

/* These can share a name. Then the types say which of them is meant: 8.6 */
static bool can_share(const entity *e) { return e->kind == IS_VALUE || e->kind == IS_FUNCTION || e->kind == IS_PROCEDURE; }

/* What a name can mean: how many there are, and how many of them are of the type that is wanted. The one is the first of these. */
typedef struct { entity *is; int count, fit; } meaning;

/* What is wanted of a name: a procedure, or anything else, and that of this type unless it is NULL */
typedef struct { const ada_type *type; bool procedure; } wish;

static bool alike(const ada_type *a, const ada_type *b)
{
	return a == b || (a->kind == TYPE_NUMBER && b->kind == TYPE_INTEGER) || (a->kind == TYPE_INTEGER && b->kind == TYPE_NUMBER);
}

static void weigh(meaning *m, entity *e, wish wanted)
{
	const bool fits = wanted.procedure ? e->kind == IS_PROCEDURE
	                                   : e->kind != IS_PROCEDURE && (!wanted.type || alike(e->subtype.type, wanted.type));
	if (fits ? !m->fit : !m->is) m->is = e;
	m->fit += fits;
	m->count++;
}

/* The innermost declaration of a name hides the others, unless all of them can share it. One in a package that is used is hidden by any. */
static meaning mean(const translator *t, const char *name, int package, wish wanted)
{
	meaning m = { NULL, 0, 0 };
	for (int i = package ? 0 : t->visible_count; i-- > 0; ) {
		entity *e = t->visible[i];
		if (!ada_same(e->name, name)) continue;
		if (!can_share(e)) return m.count ? m : (meaning){ e, 1, 1 };
		weigh(&m, e, wanted);
	}
	for (int i = 0; i < t->given; i++) {
		entity *e = &t->entities[i];
		if (!e->package || !(package ? e->package == package : t->use[e->package]) || !ada_same(e->name, name)) continue;
		if (can_share(e)) weigh(&m, e, wanted);
		else if (!m.count) return (meaning){ e, 1, 1 };
	}
	return m;
}

static const char *what(const entity *e)
{
	switch (e->kind) {
	case IS_TYPE: return "a type";
	case IS_VARIABLE: return "a variable";
	case IS_COUNTER: return "the counter of a loop";
	case IS_CONSTANT: return "a constant";
	case IS_NUMBER: return "a number";
	case IS_VALUE: return "a value";
	case IS_FUNCTION: return "a function";
	case IS_PROCEDURE: return "a procedure";
	case IS_EXCEPTION: return "an exception";
	case IS_LOOP: return e->loop->kind == TREE_LOOP ? "the name of a loop" : "the name of a block";
	case IS_PROGRAM: return "the program itself";
	}
	return "";
}

/* Nothing that can be seen has this name. Perhaps it is in a package, or not in this part of Ada, or it is only written wrong. */
static void unknown(translator *t, const word *name, int package)
{
	static const char *const beyond[] = {
		"Float", "Long_Float", "Short_Float", "Character", "String", "Wide_Character", "Wide_String", "Wide_Wide_Character", "Wide_Wide_String",
		"Duration", "Long_Integer", "Long_Long_Integer", "Short_Integer", "Short_Short_Integer", "Tasking_Error", "Standard", "ASCII",
		"Get", "Get_Line", "Get_Immediate", "Set_Col", "Skip_Line", "End_Of_File", "New_Page",
	};
	static const char *const elsewhere[] = { "print", "println", "printf", "puts", "echo", "write", "writeln" };
	const char *best = NULL;
	size_t distance = SIZE_MAX;
	for (int p = WHALEY; p < PACKAGES && !package; p++) {
		const char *is = package_name(t, p);
		if (!is || !mean(t, name->text, p, (wish){ NULL, false }).count) continue;
		if (t->with[p]) ada_complain(t, name, "%.70s is in %.70s, and that is not used here: \"use %.70s;\", or else %.70s.%.70s.", name->text, is, is,
		                             is, name->text);
		else ada_complain(t, name, "%.70s is in %.70s: \"with %.70s; use %.70s;\" at the top.", name->text, is, is, is);
		return;
	}
	for (size_t i = 0; i < sizeof beyond / sizeof *beyond; i++)
		if (ada_same(name->text, beyond[i])) {
			ada_complain(t, name, "%s is not in this part of Ada.", beyond[i]);
			return;
		}
	for (size_t i = 0; i < sizeof elsewhere / sizeof *elsewhere; i++)
		if (ada_same(name->text, elsewhere[i])) {
			ada_complain(t, name, "There is no %s here. Put_Line prints a text.", name->text);
			return;
		}
	for (int i = 0; i < t->visible_count && !package; i++) consider(name->text, t->visible[i]->name, &best, &distance);
	for (int i = 0; i < t->given; i++) {
		const entity *e = &t->entities[i];
		if (e->package && (package ? e->package == package : t->use[e->package])) consider(name->text, e->name, &best, &distance);
	}
	if (package) ada_complain(t, name, best ? "There is no %.70s in %.70s. Perhaps it is %.70s." : "There is no %.70s in %.70s.", name->text,
	                          package_name(t, package), best);
	else ada_complain(t, name, best ? "There is no %.70s here. Perhaps it is %.70s." : "There is no %.70s here.", name->text, best);
}

/* Which package a name is that of, whether or not the program has it: Ada.Text_IO, and Whaley or that of the game. 0 is none of them. */
static int package_called(const translator *t, const tree *n)
{
	const int game = t->own ? OWN : WHALEY;
	if (n->kind == TREE_NAME) return ada_same(n->at->text, package_name(t, game)) ? game : NO_PACKAGE;
	if (n->kind != TREE_SELECTED || n->a->kind != TREE_NAME) return NO_PACKAGE;
	return ada_same(n->a->at->text, "Ada") && ada_same(n->name->text, "Text_IO") ? TEXT_IO : NO_PACKAGE;
}

/* The first word of something */
static const word *first(const tree *n)
{
	switch (n->kind) {
	case TREE_SELECTED: case TREE_ATTRIBUTE: case TREE_APPLY: case TREE_QUALIFIED: case TREE_BINARY: case TREE_SHORT: case TREE_IN: case TREE_RANGE:
	case TREE_SUBTYPE: return first(n->a);
	default: return n->at;
	}
}

/* The package before the point in Whaley.Left. Without one there is a complaint, unless nobody wants it. */
static int package_of(translator *t, const tree *n, bool quiet)
{
	const word *at = first(n);
	const meaning hides = mean(t, at->text, 0, (wish){ NULL, false });
	const int package = n->kind == TREE_NAME || n->kind == TREE_SELECTED ? package_called(t, n) : NO_PACKAGE;
	if (package && !hides.count && t->with[package]) return package;
	if (quiet) return NO_PACKAGE;
	if (hides.count) ada_complain(t, at, "%.70s is %s, and there is nothing to choose in it.", at->text, what(hides.is));
	else if (package) ada_complain(t, at, "\"with %.70s;\" is missing at the top.", package_name(t, package));
	else not_here(t, at);
	return NO_PACKAGE;
}

static const word *last_name(const tree *n) { return n->kind == TREE_NAME ? n->at : n->name; }
static bool is_name(const tree *n) { return n->kind == TREE_NAME || n->kind == TREE_SELECTED; }

/* What a name means, without a complaint */
static meaning mean_quietly(translator *t, const tree *n, wish wanted)
{
	const int package = n->kind == TREE_SELECTED ? package_of(t, n->a, true) : NO_PACKAGE;
	if (n->kind == TREE_SELECTED && !package) return (meaning){ NULL, 0, 0 };
	return mean(t, last_name(n)->text, package, wanted);
}

/* What a name stands for, or NULL after a complaint */
static entity *resolve(translator *t, tree *n, wish wanted)
{
	const word *name = last_name(n);
	if (package_called(t, n) && !mean(t, first(n)->text, 0, wanted).count) {
		ada_complain(t, first(n), "%.70s is a package, and this has to be something in it.", package_name(t, package_called(t, n)));
		return NULL;
	}
	const int package = n->kind == TREE_SELECTED ? package_of(t, n->a, false) : NO_PACKAGE;
	if (n->kind == TREE_SELECTED && !package) return NULL;
	const meaning m = mean(t, name->text, package, wanted);
	if (!m.count) {
		unknown(t, name, package);
	} else if (m.is->begun) {
		ada_complain(t, name, "%.70s is what is being declared here, and can't be used before that is over.", name->text);
	} else if (m.count > 1 && m.fit != 1) {
		ada_complain(t, name, "%.70s has several meanings here. A type before it says which%s.", name->text, t->own ? "" : ", such as Side'(Left)");
	} else {
		return n->is = m.is;
	}
	return NULL;
}

/* ---- types ---- */

static const ada_subtype *new_subtype(translator *t, ada_subtype is)
{
	ada_subtype *s = &t->subtypes[t->subtype_count++];
	*s = is;
	return s;
}

/* The type that a name stands for, or NULL without a complaint */
static const ada_subtype *type_named(translator *t, const tree *n)
{
	const entity *e = is_name(n) ? mean_quietly(t, n, (wish){ NULL, false }).is : NULL;
	return e && e->kind == IS_TYPE && !e->begun ? &e->subtype : NULL;
}

/* The same with a complaint */
static const ada_subtype *type_mark(translator *t, tree *n)
{
	if (!is_name(n)) {
		ada_complain(t, first(n), "This has to be a type.");
		return NULL;
	}
	const entity *e = resolve(t, n, (wish){ NULL, false });
	if (!e) return NULL;
	if (e->kind == IS_TYPE) return &e->subtype;
	ada_complain(t, last_name(n), "%.70s is %s, and this has to be a type.", e->name, what(e));
	return NULL;
}

/* 3, or Left, or 11 .. 20 */
static const char *shown_range(translator *t, const ada_type *type, int64_t low, int64_t high)
{
	char *text = ada_room(t);
	pen to = { text, sizeof t->shown[0], 0 };
	if (low > high) return "empty";
	for (int64_t n = low; ; n = high) {
		if (type->values) pen_write(&to, "%.70s", type->values[n]);
		else pen_write(&to, "%" PRId64, n);
		if (n == high) return text;
		pen_write(&to, " .. ");
	}
}

/* ---- calculating with ranges ---- */

static int64_t least(int64_t x, int64_t y) { return x < y ? x : y; }
static int64_t most(int64_t x, int64_t y) { return x > y ? x : y; }

/* These stay within 64 bits, as the machine raises an exception where it would have to go further. */
static int64_t sum(int64_t x, int64_t y) { int64_t n; return number_add(x, y, &n) ? n : x < 0 ? INT64_MIN : INT64_MAX; }
static int64_t difference(int64_t x, int64_t y) { int64_t n; return number_subtract(x, y, &n) ? n : x < y ? INT64_MIN : INT64_MAX; }
static int64_t product(int64_t x, int64_t y) { int64_t n; return number_multiply(x, y, &n) ? n : (x < 0) != (y < 0) ? INT64_MIN : INT64_MAX; }

static void is_known(tree *n, const ada_type *type, int64_t value)
{
	n->type = type;
	n->known = true;
	n->value = n->low = n->high = value;
}

/* If there is no number between these, then nothing gets there, and it doesn't matter. */
static void is_between(tree *n, const ada_type *type, int64_t low, int64_t high)
{
	n->type = type;
	n->low = low <= high ? low : type->low;
	n->high = low <= high ? high : type->high;
}

static void find_range(tree *n, word_kind operator, const tree *a, const tree *b)
{
	const int64_t corner[] = { product(a->low, b->low), product(a->low, b->high), product(a->high, b->low), product(a->high, b->high) };
	const int64_t widest = most(1, most(most(b->high, difference(0, b->high)), most(b->low, difference(0, b->low))));      /* so far is b from 0 */
	int64_t low = INT64_MIN, high = INT64_MAX;
	switch (operator) {
	case SIGN_PLUS: low = sum(a->low, b->low); high = sum(a->high, b->high); break;
	case SIGN_MINUS: low = difference(a->low, b->high); high = difference(a->high, b->low); break;
	case SIGN_TIMES:
		low = least(least(corner[0], corner[1]), least(corner[2], corner[3]));
		high = most(most(corner[0], corner[1]), most(corner[2], corner[3]));
		break;
	case SIGN_OVER:                /* never further from 0 than a */
		low = least(a->low, difference(0, a->high));
		high = most(a->high, difference(0, a->low));
		if (b->low <= 0) break;
		low = a->low < 0 ? a->low / b->low : a->low / b->high;
		high = a->high < 0 ? a->high / b->high : a->high / b->low;
		break;
	case WORD_rem:                 /* has the sign of a */
		low = a->low >= 0 ? 0 : most(a->low, 1 - widest);
		high = a->high <= 0 ? 0 : least(a->high, widest - 1);
		break;
	case WORD_mod:                 /* and this has the sign of b */
		low = b->low >= 0 ? 0 : b->low + 1;
		high = b->high <= 0 ? 0 : b->high - 1;
		break;
	default: break;
	}
	is_between(n, n->type, low, high);
}

/* ---- values: 4.4 ---- */

static const char too_large[] = "This number is too large. There is room for 64 bits.";

static bool value(translator *t, tree *n, const ada_type *wanted);

typedef enum { FIRST, LAST, RANGE, SUCC, PRED, POS, VAL, IMAGE, ATTRIBUTES } attribute;

static const char *const attributes[] = { "First", "Last", "Range", "Succ", "Pred", "Pos", "Val", "Image" };

static attribute attribute_called(const word *name)
{
	int a = 0;
	while (a < ATTRIBUTES && !ada_same(name->text, attributes[a])) a++;
	return (attribute)a;
}

static bool compares(word_kind kind) { return kind >= SIGN_EQUAL && kind <= SIGN_GREATER_EQUAL; }

static bool is_logic(word_kind kind) { return kind == WORD_and || kind == WORD_or || kind == WORD_xor; }

static const ada_type *common(translator *t, const tree *a, const tree *b);

/* The type of a value as far as it says so itself. It is `number` for one that has none of its own, and NULL if a name in it has several
 * meanings, or if something is wrong, which comes out later. */
static const ada_type *own_type(translator *t, const tree *n)
{
	const ada_subtype *type;
	meaning m;
	switch (n->kind) {
	case TREE_NUMBER: return t->number;
	case TREE_NAME: case TREE_SELECTED:
		m = mean_quietly(t, n, (wish){ NULL, false });
		if (m.count != 1) return NULL;
		return m.is->kind == IS_NUMBER ? t->number : m.is->kind == IS_PROCEDURE || m.is->kind == IS_TYPE ? NULL : m.is->subtype.type;
	case TREE_ATTRIBUTE:
		type = type_named(t, n->a);
		return attribute_called(n->name) == POS ? t->number : type && attribute_called(n->name) < IMAGE ? type->type : NULL;
	case TREE_APPLY: case TREE_QUALIFIED:
		type = type_named(t, n->a);
		return type ? type->type : NULL;
	case TREE_PAREN: return own_type(t, n->a);
	case TREE_UNARY: return n->at->kind == WORD_not ? t->truth : own_type(t, n->a);
	case TREE_BINARY: return compares(n->at->kind) || is_logic(n->at->kind) ? t->truth : common(t, n->a, n->b);
	case TREE_SHORT: case TREE_IN: return t->truth;
	case TREE_CHOICE: return n->c ? common(t, n->b, n->c) : t->truth;
	default: return NULL;
	}
}

/* The type that two values have to have if both have the same */
static const ada_type *common(translator *t, const tree *a, const tree *b)
{
	const ada_type *x = own_type(t, a), *y = own_type(t, b);
	if (x && x != t->number) return x;
	if (y && y != t->number) return y;
	return x == y ? x : NULL;
}

static bool wrong_type(translator *t, const tree *n, const ada_type *wanted)
{
	const ada_type *is = n->type;
	if (ada_same(is->name, wanted->name)) return ada_complain(t, first(n), "There are two types called %.70s here, and this has the wrong one.", is->name);
	return ada_complain(t, first(n), is->kind == TYPE_NUMBER ? "This is %.70s, and it has to be of the type %.70s."
	                                 : is->kind == TYPE_INTEGER && wanted->kind == TYPE_INTEGER
	                                 ? "This has the type %.70s, and it has to be %.70s. %.70s (...) converts it."
	                                 : "This has the type %.70s, and it has to be %.70s.", is->name, wanted->name, wanted->name);
}

/* What is known before the program runs has no value if finding it would raise something, and that is a mistake: 4.9 (34). But where nobody
 * ever gets to it, such as to the 1 / 0 in (if True then 2 else 1 / 0), it doesn't matter what it is: 4.9 (32 and 33) */
static bool matters(translator *t, tree *n, const ada_type *type)
{
	if (t->idle) is_known(n, type, least(most(0, type->low), type->high));
	return !t->idle;
}

/* And it has to be one that its type can count: 4.9 (35) */
static bool settled(translator *t, const tree *n)
{
	if (!n->known || t->idle || n->type->kind == TYPE_NUMBER || (n->value >= n->type->low && n->value <= n->type->high)) return true;
	return ada_complain(t, first(n), "This is %" PRId64 ", and %.70s only goes from %" PRId64 " to %" PRId64 ".", n->value, n->type->name,
	                    n->type->low, n->type->high);
}

/* The type fits. Where only a number is wanted, any integer type does: 3.4.1 (7) */
static bool fits(const ada_type *is, const ada_type *wanted) { return is == wanted || (wanted->kind == TYPE_NUMBER && is->kind == TYPE_INTEGER); }

/* The type fits, or it can: a number takes the type that it has to have. */
static bool takes_type(tree *n, const ada_type *wanted)
{
	if (n->type->kind == TYPE_NUMBER && wanted->kind == TYPE_INTEGER) n->type = wanted;
	return fits(n->type, wanted);
}

/* A value of this type */
static bool value_of(translator *t, tree *n, const ada_type *wanted)
{
	if (n->kind == TREE_TEXT) return ada_complain(t, n->at, "This is a text, and it has to be %s%.70s.", wanted->kind == TYPE_NUMBER ? "" : "of the type ", wanted->name);
	if (!value(t, n, wanted)) return false;
	if (!takes_type(n, wanted)) return wrong_type(t, n, wanted);
	return settled(t, n);
}

/* A value of any integer type, or without one */
static bool value_of_number(translator *t, tree *n, const char *who)
{
	const ada_type *type = own_type(t, n);
	if (!value(t, n, type ? type : t->integer)) return false;
	if (n->type->kind == TYPE_INTEGER || n->type->kind == TYPE_NUMBER) return true;
	return ada_complain(t, first(n), "%s takes a number, and this has the type %.70s.", who, n->type->name);
}

static bool named_value(translator *t, tree *n, const ada_type *wanted)
{
	const entity *e = resolve(t, n, (wish){ wanted, false });
	if (!e) return false;
	switch (e->kind) {
	case IS_NUMBER: is_known(n, t->number, e->value); return true;
	case IS_VALUE: is_known(n, e->subtype.type, e->value); break;
	case IS_CONSTANT:
		if (e->known) { is_known(n, e->subtype.type, e->value); break; }
		is_between(n, e->subtype.type, e->subtype.low, e->subtype.high);
		break;
	case IS_VARIABLE: case IS_COUNTER: case IS_FUNCTION: is_between(n, e->subtype.type, e->subtype.low, e->subtype.high); break;
	default: return ada_complain(t, last_name(n), "%.70s is %s, and this has to be a value.", e->name, what(e));
	}
	n->nominal = &e->subtype;
	return true;
}

/* Integer (x), and Integer'(x): both have to be in the range of the type. 4.6 and 4.7 */
static bool in_range_of(translator *t, tree *n, const ada_subtype *type, const tree *x)
{
	n->nominal = type;
	if (!x->known) { is_between(n, type->type, most(x->low, type->low), least(x->high, type->high)); return true; }
	if (x->value >= type->low && x->value <= type->high) { is_known(n, type->type, x->value); return true; }
	return !matters(t, n, type->type) || ada_complain(t, first(x), "This is %s, and %.70s is %s.", shown_range(t, type->type, x->value, x->value), type->name,
	                    shown_range(t, type->type, type->low, type->high));
}

/* The one value in brackets, or NULL after a complaint */
static tree *only_one(translator *t, tree *n, const char *who, const char *called)
{
	tree *x = n->b;
	if (x->next) ada_complain(t, first(x->next), "%.70s takes one value.", who);
	else if (x->kind != TREE_NAMED) return x;
	else if (called && ada_same(x->at->text, called)) return x->a;
	else if (called) ada_complain(t, x->at, "What %.70s takes is called %s, and not %.70s.", who, called, x->at->text);
	else ada_complain(t, x->at, "Here the value has no name.");
	return NULL;
}

/* A type before brackets is a conversion. A call that takes something is a statement in this part of Ada, and no value. */
static bool conversion(translator *t, tree *n)
{
	const word *at = first(n);
	if (!is_name(n->a)) return ada_complain(t, n->at, "Nothing in this part of Ada has brackets here.");
	const entity *e = resolve(t, n->a, (wish){ NULL, false });
	if (!e) return false;
	if (e->kind == IS_FUNCTION) return ada_complain(t, n->b->at, "%.70s takes nothing.", e->name);
	if (e->kind != IS_TYPE) return ada_complain(t, at, "%.70s is %s, and that has no brackets here.", e->name, what(e));
	tree *x = only_one(t, n, e->name, NULL);
	const ada_subtype *to = &e->subtype;
	if (!x) return false;
	if (to->type->kind == TYPE_INTEGER ? !value_of_number(t, x, e->name) : !value_of(t, x, to->type)) return false;
	n->c = x;
	return in_range_of(t, n, to, x);
}

static bool qualified(translator *t, tree *n)
{
	const ada_subtype *type = type_mark(t, n->a);
	tree *x = type ? only_one(t, n, type->name, NULL) : NULL;
	if (!x || !value(t, x, type->type)) return false;
	if (!takes_type(x, type->type)) return wrong_type(t, x, type->type);
	n->c = x;
	return in_range_of(t, n, type, x);
}

/* The type before a ', or that of the value there. Integer'Image (3) is about the 3, and Taps'Image about Taps: that goes into c. */
static const ada_type *about(translator *t, tree *n)
{
	const attribute is = attribute_called(n->name);
	char name[80];
	snprintf(name, sizeof name, "'%.70s", is < ATTRIBUTES ? attributes[is] : n->name->text);
	const ada_subtype *subtype = type_named(t, n->a);
	const ada_type *type = subtype ? subtype->type : NULL;
	if (is == ATTRIBUTES) {
		ada_complain(t, n->name, "%s is not in this part of Ada. 'First, 'Last, 'Range, 'Succ, 'Pred, 'Pos, 'Val and 'Image are.", name);
		return NULL;
	}
	if (!subtype) {
		if (is != IMAGE) { type_mark(t, n->a); return NULL; }
		if (n->b) { ada_complain(t, n->b->at, "The value is before the 'Image, and nothing after it."); return NULL; }
		if (!value(t, n->a, NULL) || !settled(t, n->a)) return NULL;
		n->c = n->a;
		return n->a->type;
	}
	resolve(t, n->a, (wish){ NULL, false });
	if (is <= RANGE) {
		if (n->b) { ada_complain(t, first(n->b), "%s takes nothing.", name); return NULL; }
		return type;
	}
	if (!n->b) { ada_complain_after(t, n->name, "%s takes a value in brackets.", name); return NULL; }
	if (!(n->c = only_one(t, n, name, "Arg"))) return NULL;
	if (is == VAL ? !value_of_number(t, n->c, "'Val") || !settled(t, n->c) : !value_of(t, n->c, type)) return NULL;
	return type;
}

/* 3.5 (11 to 27) and 3.5.5 */
static bool attribute_value(translator *t, tree *n)
{
	const attribute is = attribute_called(n->name);
	const ada_type *type = about(t, n);
	if (!type) return false;
	const tree *x = n->c;
	const int64_t step = is == SUCC ? 1 : is == PRED ? -1 : 0;
	int64_t next;
	switch (is) {
	case FIRST: is_known(n, type, type_named(t, n->a)->low); return true;
	case LAST: is_known(n, type, type_named(t, n->a)->high); return true;
	case RANGE: return ada_complain(t, n->name, "This is a range, and it has to be a value.");
	case IMAGE: return ada_complain(t, n->name, "A text can only be in Put and Put_Line in this part of Ada.");
	case POS:
		if (x->known) is_known(n, t->number, x->value);
		else is_between(n, t->number, x->low, x->high);
		return true;
	default:
		if (!x->known) { is_between(n, type, most(sum(x->low, step), type->low), least(sum(x->high, step), type->high)); return true; }
		if (!number_add(x->value, step, &next) || next < type->low || next > type->high)
			return !matters(t, n, type) || ada_complain(t, n->name, "There is no such value in %.70s.", type->name);
		is_known(n, type, next);
		return true;
	}
}

/* An operator of a type that is in a package can only be seen where that is used: 8.4 */
static bool can_see(translator *t, const word *operator, const ada_type *type)
{
	return !type->package || t->use[type->package]
	       || ada_complain(t, operator, "%s for %s is in %s, and that is not used here: \"use %s;\".", ada_shown(t, operator), type->name,
	                       package_name(t, type->package), package_name(t, type->package));
}

/* Both sides of an operator, which have the same type. If they don't say themselves which, only Integer comes into question. */
static bool two(translator *t, tree *n, const ada_type *type)
{
	if (!type) type = t->integer;
	if (!value(t, n->a, type) || !value(t, n->b, type)) return false;
	if (!takes_type(n->a, type) || !takes_type(n->b, type))
		return ada_complain(t, n->at, "%s takes two values of the same type, and here are %.70s and %.70s.%s", ada_shown(t, n->at), n->a->type->name,
		                    n->b->type->name, n->a->type->kind == TYPE_INTEGER && n->b->type->kind == TYPE_INTEGER ? " A type with brackets converts one: Integer (...)." : "");
	return n->a->known == n->b->known || (settled(t, n->a) && settled(t, n->b));
}

static bool comparison(translator *t, tree *n)
{
	if (!two(t, n, common(t, n->a, n->b)) || !can_see(t, n->at, n->a->type)) return false;
	is_between(n, t->truth, 0, 1);
	if (!n->a->known || !n->b->known) return true;
	const int64_t x = n->a->value, y = n->b->value;
	const word_kind is = n->at->kind;
	is_known(n, t->truth, is == SIGN_EQUAL ? x == y : is == SIGN_NOT_EQUAL ? x != y : is == SIGN_LESS ? x < y : is == SIGN_LESS_EQUAL ? x <= y
	                      : is == SIGN_GREATER ? x > y : x >= y);
	return true;
}

/* The same as value_of() for what is only found if somebody gets there */
static bool value_if(translator *t, bool reached, tree *n, const ada_type *wanted)
{
	t->idle += !reached;
	const bool good = value_of(t, n, wanted);
	t->idle -= !reached;
	return good;
}

/* and, or, xor, and then, or else */
static bool logic(translator *t, tree *n)
{
	const tree *a = n->a;
	if (!value_of(t, n->a, t->truth)) return false;
	if (!value_if(t, n->kind != TREE_SHORT || !a->known || a->value == (n->at->kind == WORD_and), n->b, t->truth)) return false;
	is_between(n, t->truth, 0, 1);
	if (!n->a->known || !n->b->known) return true;
	const bool x = n->a->value, y = n->b->value;
	is_known(n, t->truth, n->at->kind == WORD_and ? x && y : n->at->kind == WORD_or ? x || y : x != y);
	return true;
}

/* 4.5.6. The machine has no card for this, so both have to be known. */
static bool power(translator *t, tree *n, const ada_type *type)
{
	if (!value(t, n->a, type) || !value_of(t, n->b, t->integer)) return false;
	if (n->a->type->kind != TYPE_INTEGER && n->a->type->kind != TYPE_NUMBER) return wrong_type(t, n->a, t->number);
	if (!n->a->known || !n->b->known) return ada_complain(t, n->at, "\"**\" is only for numbers that are known before the program runs, in this part of Ada.");
	const int64_t base = n->a->value;
	int64_t times = n->b->value, result = 1;
	if (times < 0) return !matters(t, n, n->a->type) || ada_complain(t, first(n->b), "After \"**\" there is no number below 0.");
	if (base >= -1 && base <= 1 && times > 2) times = 2 - times % 2;               /* these come round */
	for (; times > 0 && result; times--)
		if (!number_multiply(result, base, &result)) return !matters(t, n, n->a->type) || ada_complain(t, n->at, too_large);
	is_known(n, n->a->type, result);
	return true;
}

/* A number, wherever it is one that is wanted: with the type of the others, or else with that which comes from outside */
static const ada_type *number_type(translator *t, const tree *n, const ada_type *wanted)
{
	const ada_type *type = own_type(t, n);
	if (type && type != t->number) return type;
	return wanted && wanted->kind == TYPE_INTEGER ? wanted : type ? type : t->integer;
}

static bool are_numbers(translator *t, const tree *n, const tree *x)
{
	if (x->type->kind == TYPE_INTEGER || x->type->kind == TYPE_NUMBER) return true;
	return ada_complain(t, n->at, "%s is for numbers, and here is the type %.70s.", ada_shown(t, n->at), x->type->name);
}

static bool calculation(translator *t, tree *n, const ada_type *wanted)
{
	const ada_type *type = number_type(t, n, wanted);
	const word_kind is = n->at->kind;
	if (is == SIGN_JOIN) return ada_complain(t, n->at, "A text can only be in Put and Put_Line in this part of Ada.");
	if (is == SIGN_POWER) return power(t, n, number_type(t, n->a, wanted));
	if (!two(t, n, type) || !are_numbers(t, n, n->a)) return false;
	n->type = n->a->type;
	const int64_t x = n->a->value, y = n->b->value;
	int64_t result = 0;
	if (!n->a->known || !n->b->known) { find_range(n, is, n->a, n->b); return true; }
	if (!y && (is == SIGN_OVER || is == WORD_rem || is == WORD_mod)) return !matters(t, n, n->type) || ada_complain(t, n->at, "This divides by 0.");
	if (!(is == SIGN_PLUS ? number_add(x, y, &result) : is == SIGN_MINUS ? number_subtract(x, y, &result)
	      : is == SIGN_TIMES ? number_multiply(x, y, &result) : is == SIGN_OVER ? number_divide(x, y, &result)
	      : is == WORD_rem ? number_rem(x, y, &result) : number_mod(x, y, &result)))
		return !matters(t, n, n->type) || ada_complain(t, n->at, too_large);
	is_known(n, n->type, result);
	return true;
}

static bool one_operand(translator *t, tree *n, const ada_type *wanted)
{
	tree *a = n->a;
	if (n->at->kind == WORD_not) {
		if (!value_of(t, a, t->truth)) return false;
		is_between(n, t->truth, 0, 1);
		if (a->known) is_known(n, t->truth, !a->value);
		return true;
	}
	if (!value(t, a, number_type(t, a, wanted)) || !are_numbers(t, n, a)) return false;
	const bool less = n->at->kind == SIGN_MINUS, distance = n->at->kind == WORD_abs;
	int64_t low = a->low, high = a->high;
	if (a->known) {
		int64_t x = a->value;
		if ((less || (distance && x < 0)) && !number_subtract(0, x, &x)) return !matters(t, n, a->type) || ada_complain(t, n->at, too_large);
		is_known(n, a->type, x);
		return true;
	}
	if (less || (distance && high <= 0)) low = difference(0, a->high), high = difference(0, a->low);
	else if (distance && low < 0) high = most(high, difference(0, low)), low = 0;
	is_between(n, a->type, low, high);
	return true;
}

/* A range or a value of this type, in the choices after `in` and `when`. If it is known, then its numbers are from low to high. */
static bool ranged(translator *t, tree *n, const ada_type *type)
{
	const ada_subtype *named = type_named(t, n);
	if (n->kind == TREE_ATTRIBUTE && attribute_called(n->name) == RANGE) {
		if (!about(t, n)) return false;
		named = type_named(t, n->a);
	} else if (named) {
		resolve(t, n, (wish){ NULL, false });
	}
	if (named) {
		n->type = named->type;
		if (!fits(n->type, type)) return wrong_type(t, n, type);
		n->known = true;
		n->low = named->low;
		n->high = named->high;
		return true;
	}
	if (n->kind != TREE_RANGE) return value_of(t, n, type);
	if (!value_of(t, n->a, type) || !value_of(t, n->b, type)) return false;
	n->type = type;
	n->known = n->a->known && n->b->known;
	n->low = n->a->low;
	n->high = n->b->high;
	return true;
}

/* The type that a range or a type has by itself, in the same way as own_type() */
static const ada_type *ranged_type(translator *t, const tree *n)
{
	const ada_subtype *named = type_named(t, n->kind == TREE_ATTRIBUTE || n->kind == TREE_SUBTYPE ? n->a : n);
	if (named && !(n->kind == TREE_ATTRIBUTE && attribute_called(n->name) == POS)) return named->type;
	return n->kind == TREE_RANGE ? common(t, n->a, n->b) : own_type(t, n);
}

/* 4.5.2 */
static bool membership(translator *t, tree *n)
{
	const ada_type *type = own_type(t, n->a);
	bool known = true, among = false;
	for (const tree *c = n->b; c && (!type || type == t->number); c = c->next) {
		const ada_type *other = ranged_type(t, c);
		if (other) type = other;
	}
	if (!value(t, n->a, type)) return false;
	if (!type) type = n->a->type;
	if (!takes_type(n->a, type)) return wrong_type(t, n->a, type);
	for (tree *c = n->b; c; c = c->next) {
		t->idle += among;                              /* 4.9 (32.6) */
		const bool good = ranged(t, c, type);
		t->idle -= among;
		if (!good) return false;
		known = known && c->known;
		among = among || (c->known && n->a->known && n->a->value >= c->low && n->a->value <= c->high);
	}
	is_between(n, t->truth, 0, 1);
	if (known && n->a->known) is_known(n, t->truth, among != n->flag);
	return n->known || settled(t, n->a);
}

/* 4.5.7 */
static bool choice(translator *t, tree *n, const ada_type *wanted)
{
	const ada_type *type = wanted && wanted != t->number ? wanted : n->c ? common(t, n->b, n->c) : t->truth;
	if (!type) type = t->integer;
	if (!value_of(t, n->a, t->truth)) return false;
	const int no = n->a->known && !n->a->value, yes = n->a->known && n->a->value;
	t->idle += no;
	const bool good = value(t, n->b, type) && (takes_type(n->b, type) || wrong_type(t, n->b, type));
	t->idle -= no;
	if (!good) return false;
	if (!n->c) {
		if (n->b->type != t->truth) return ada_complain(t, n->at, "Without an \"else\" this has no value if the condition is False.");
		is_between(n, t->truth, 0, 1);
		if (n->a->known && n->b->known) is_known(n, t->truth, !n->a->value || n->b->value);
		return true;
	}
	t->idle += yes;
	const bool also = value(t, n->c, type) && (takes_type(n->c, type) || wrong_type(t, n->c, type));
	t->idle -= yes;
	if (!also) return false;
	is_between(n, type, least(n->b->low, n->c->low), most(n->b->high, n->c->high));
	if (n->a->known && n->b->known && n->c->known) is_known(n, type, n->a->value ? n->b->value : n->c->value);
	return n->known || ((no || settled(t, n->b)) && (yes || settled(t, n->c)));
}

/* Finds the type of a value, and what else there is to find about it. If its name has several meanings, the wanted type counts. Whoever
 * needs that type has to look whether it has it. */
static bool value(translator *t, tree *n, const ada_type *wanted)
{
	const tree *a = n->a;
	switch (n->kind) {
	case TREE_NUMBER: is_known(n, t->number, n->at->number); return true;
	case TREE_TEXT: return ada_complain(t, n->at, "A text can only be in Put and Put_Line in this part of Ada.");
	case TREE_NAME: case TREE_SELECTED: return named_value(t, n, wanted);
	case TREE_ATTRIBUTE: return attribute_value(t, n);
	case TREE_APPLY: return conversion(t, n);
	case TREE_QUALIFIED: return qualified(t, n);
	case TREE_PAREN:
		if (!value(t, n->a, wanted)) return false;
		n->type = a->type; n->known = a->known; n->value = a->value; n->low = a->low; n->high = a->high;
		return true;
	case TREE_UNARY: return one_operand(t, n, wanted);
	case TREE_BINARY: return compares(n->at->kind) ? comparison(t, n) : is_logic(n->at->kind) ? logic(t, n) : calculation(t, n, wanted);
	case TREE_SHORT: return logic(t, n);
	case TREE_IN: return membership(t, n);
	case TREE_CHOICE: return choice(t, n, wanted);
	default: return ada_complain(t, first(n), "This has to be a value.");
	}
}

/* What Put and Put_Line take: texts, and images of values, with & between them */
static bool text(translator *t, tree *n, const char *who)
{
	switch (n->kind) {
	case TREE_TEXT: return true;
	case TREE_PAREN: return text(t, n->a, who);
	case TREE_BINARY:
		if (n->at->kind == SIGN_JOIN) return text(t, n->a, who) && text(t, n->b, who);
		break;
	case TREE_ATTRIBUTE:
		if (attribute_called(n->name) == IMAGE) return about(t, n) != NULL;
		break;
	case TREE_CHOICE: return ada_complain(t, n->at, "\"if\" can't be in a text in this part of Ada.");
	default: break;
	}
	if (!value(t, n, NULL)) return false;
	if (n->type == t->number) return ada_complain(t, first(n), "%s takes a text. Integer'Image makes one of this number.", who);
	const bool is_object = is_name(n) && n->is->kind != IS_VALUE;
	return ada_complain(t, first(n), "%s takes a text. %.70s'Image makes one of this value.", who, is_object ? last_name(n)->text : n->type->name);
}

/* ---- declarations: 3 ---- */

/* What is declared inside of something can't be seen after it. */
typedef struct { int visible, region; bool use[PACKAGES]; } scope;

static scope enter(translator *t)
{
	scope s = { .visible = t->visible_count, .region = t->region };
	memcpy(s.use, t->use, sizeof s.use);
	t->region = ++t->regions;
	return s;
}

static void leave(translator *t, scope s)
{
	t->visible_count = s.visible;
	t->region = s.region;
	memcpy(t->use, s.use, sizeof s.use);
}

/* From here on it can be seen, unless it has begun only. In one region a name is there once, unless all that have it can share it. */
static entity *declare(translator *t, const word *name, entity is)
{
	is.name = name->text;
	is.line = name->line;
	is.region = t->region;
	for (int i = t->visible_count; i-- > 0 && t->visible[i]->region == t->region; ) {
		const entity *e = t->visible[i];
		if (!ada_same(e->name, is.name) || (can_share(e) && can_share(&is) && e->subtype.type != is.subtype.type)) continue;
		if (e->line) ada_complain(t, name, "%.70s is declared in line %d already.", e->name, e->line);
		else ada_complain(t, name, "%.70s is something that Ada has already.", e->name);
	}
	return t->visible[t->visible_count++] = add(t, is);
}

/* A type, or a range of one. In a loop the range doesn't have to be known: then the loop itself has it, and `n` says where it is. */
static const ada_subtype *subtype(translator *t, tree *n, bool in_loop)
{
	if (n->kind != TREE_SUBTYPE) return type_mark(t, n);
	const ada_subtype *of = type_mark(t, n->a);
	tree *range = n->b;
	if (!of) return NULL;
	if (range->kind != TREE_RANGE && !(range->kind == TREE_ATTRIBUTE && attribute_called(range->name) == RANGE)) {
		ada_complain(t, first(range), "This has to be a range, such as 0 .. 10.");
		return NULL;
	}
	if (!ranged(t, range, of->type)) return NULL;
	if (!range->known && !in_loop) {
		ada_complain(t, first(range), "This range has to be known before the program runs, in this part of Ada.");
		return NULL;
	}
	if (range->known ? range->low <= range->high && (range->low < of->low || range->high > of->high)
	                 : range->a->low < of->low || range->a->high > of->high || range->b->low < of->low || range->b->high > of->high) {
		ada_complain(t, first(range), "This has to stay in %.70s, which is %s.", of->name, shown_range(t, of->type, of->low, of->high));
		return NULL;
	}
	if (of->type == t->truth && !in_loop) {
		ada_complain(t, n->at, "A range of Boolean is not in this part of Ada.");
		return NULL;
	}
	return new_subtype(t, (ada_subtype){ of->type, range->low, range->high, of->name, range->known });
}

/* Variables, constants and numbers: 3.3.1 and 3.3.2 */
static void object(translator *t, tree *n)
{
	const int first_one = t->entity_count;
	const bool number = !n->b;
	for (tree *name = n->a; name; name = name->next)
		name->is = declare(t, name->at, (entity){ .kind = number ? IS_NUMBER : n->flag ? IS_CONSTANT : IS_VARIABLE, .begun = true });
	const ada_subtype *type = number ? NULL : subtype(t, n->b, false);
	if (t->failed) return;
	if (n->flag && !n->c) {
		ada_complain(t, n->at, "A constant needs its value here.");
		return;
	}
	if (n->c && (number ? !value_of_number(t, n->c, "\"constant :=\"") : !value_of(t, n->c, type->type))) return;
	if (number && !n->c->known) {
		ada_complain(t, first(n->c), "This has to be known before the program runs. \"constant Integer\" is for a value that isn't.");
		return;
	}
	for (int i = first_one; i < t->entity_count; i++) {
		entity *e = &t->entities[i];
		if (type) e->subtype = *type;
		e->known = n->flag && n->c->known && (number || (n->c->value >= type->low && n->c->value <= type->high));
		if (e->known) e->value = n->c->value;
		e->begun = false;
	}
}

/* A list of names: 3.5.1. Or a range of numbers, which gets the smallest base range that it fits into: 3.5.4 */
static void type(translator *t, tree *n)
{
	entity *e = declare(t, n->name, (entity){ .kind = IS_TYPE, .begun = true });
	ada_type *type = &t->types[t->type_count++];
	*type = (ada_type){ .kind = n->a ? TYPE_LIST : TYPE_INTEGER, .name = n->name->text };
	int64_t low = 0, high = -1;
	n->is = e;
	if (n->a) {
		type->values = &t->values[t->value_count];
		for (tree *name = n->a; name; name = name->next) {
			t->values[t->value_count++] = name->at->text;
			declare(t, name->at, (entity){ .kind = IS_VALUE, .subtype = { .type = type }, .value = ++high });
		}
		type->high = high;
	} else {
		tree *range = n->b;
		if (range->kind != TREE_RANGE) {
			ada_complain(t, first(range), "This has to be a range, such as 0 .. 10.");
			return;
		}
		if (!value_of_number(t, range->a, "\"range\"") || !value_of_number(t, range->b, "\"range\"")) return;
		if (!range->a->known || !range->b->known) {
			ada_complain(t, first(range->a->known ? range->b : range->a), "This has to be known before the program runs.");
			return;
		}
		low = range->a->value;
		high = range->b->value;
		for (int bits = 8; bits <= 64; bits *= 2) {
			type->high = INT64_MAX >> (64 - bits);
			type->low = -type->high - 1;
			if (least(low, high) >= type->low && most(low, high) <= type->high) break;
		}
	}
	const ada_subtype all = { type, low, high, type->name, true };
	for (int i = (int)(e - t->entities); i < t->entity_count; i++) t->entities[i].subtype = all;
	e->begun = false;
}

/* with and use: 10.1.2 and 8.4 */
static void clause(translator *t, tree *n)
{
	for (tree *name = n->a; name && !t->failed; name = name->next) {
		const int package = package_called(t, name);
		if (!package) not_here(t, first(name));
		else if (n->kind == TREE_WITH) t->with[package] = true;
		else if (package_of(t, name, false)) t->use[package] = true;
	}
}

static void declarations(translator *t, tree *n)
{
	for (; n && !t->failed; n = n->next)
		switch (n->kind) {
		case TREE_OBJECT: object(t, n); break;
		case TREE_TYPE: type(t, n); break;
		case TREE_USE: clause(t, n); break;
		default: {
			entity *e = declare(t, n->name, (entity){ .kind = IS_TYPE, .begun = true });
			const ada_subtype *is = subtype(t, n->a, false);
			if (!is) return;
			e->subtype = *is;
			e->subtype.name = e->name;
			e->begun = false;
		}
		}
}

/* The names of loops and blocks are declared where the block that they are in begins, and no two in the program are the same: 5.1 */
static void declare_names(translator *t, tree *n)
{
	for (; n; n = n->next) {
		if (n->kind == TREE_LOOP || n->kind == TREE_BLOCK) {
			if (n->name) {
				for (int i = t->given; i < t->entity_count; i++)
					if (t->entities[i].kind == IS_LOOP && ada_same(t->entities[i].name, n->name->text))
						ada_complain(t, n->name, "%.70s is in line %d already.", t->entities[i].name, t->entities[i].line);
				n->is = declare(t, n->name, (entity){ .kind = IS_LOOP, .loop = n });
			}
			if (n->kind == TREE_LOOP) declare_names(t, n->c);
		} else if (n->kind == TREE_IF) {
			for (tree *arm = n->a; arm; arm = arm->next) declare_names(t, arm->b);
			declare_names(t, n->b);
		} else if (n->kind == TREE_CASE) {
			for (tree *when = n->b; when; when = when->next) declare_names(t, when->b);
		}
	}
}

/* ---- statements: 5 ---- */

static void statements(translator *t, tree *n);

static void assignment(translator *t, tree *n)
{
	tree *to = n->a;
	if (!is_name(to)) {
		ada_complain(t, first(to), "Only a variable can get a value.");
		return;
	}
	const entity *e = resolve(t, to, (wish){ NULL, false });
	if (!e) return;
	if (e->kind == IS_COUNTER) ada_complain(t, first(to), "%.70s is the counter of a loop, and only the loop changes it.", e->name);
	else if (e->kind != IS_VARIABLE) ada_complain(t, first(to), "%.70s is %s, and only a variable can get a value.", e->name, what(e));
	else value_of(t, n->b, e->subtype.type);
}

static void call(translator *t, tree *n)
{
	tree *who = n->a->kind == TREE_APPLY ? n->a->a : n->a;
	if (!is_name(who)) {
		ada_complain(t, first(who), "This is a value, and no statement.");
		return;
	}
	entity *e = resolve(t, who, (wish){ NULL, true });
	if (!e) return;
	if (e->kind == IS_PROGRAM) ada_complain(t, first(who), "A program that calls itself is not in this part of Ada.");
	else if (e->kind == IS_FUNCTION) ada_complain(t, first(who), "%.70s is a function. Its value has to be used somewhere.", e->name);
	else if (e->kind != IS_PROCEDURE) ada_complain(t, first(who), "%.70s is %s, and that alone is no statement.", e->name, what(e));
	else if (n->a->kind != TREE_APPLY) {
		if (e->takes) ada_complain_after(t, last_name(who), "%s takes a value in brackets: %s.", e->name, e->subtype.type ? e->subtype.name : "a text");
	} else if (!e->takes) {
		ada_complain(t, n->a->at, "%s takes nothing in this part of Ada.", e->name);
	} else if (!e->subtype.type && n->a->b->next) {
		ada_complain(t, first(n->a->b->next), "%s takes one text. \"&\" joins two.", e->name);
	} else if ((n->b = only_one(t, n->a, e->name, e->takes))) {
		if (e->subtype.type) value_of(t, n->b, e->subtype.type);
		else text(t, n->b, e->name);
	}
}

static int by_low(const void *a, const void *b)
{
	const tree *x = *(tree *const *)a, *y = *(tree *const *)b;
	return x->low != y->low ? (x->low > y->low) - (x->low < y->low) : (x->at > y->at) - (x->at < y->at);
}

/* Every value that there can be has to be in one of the choices, and only in one: 5.4 */
static void cover(translator *t, const tree *n, int count, bool others)
{
	const ada_subtype *nominal = n->a->nominal;
	const ada_type *type = n->a->type;
	const bool narrow = nominal && nominal->known;
	const char *who = is_name(n->a) ? last_name(n->a)->text : narrow ? nominal->name : type->name;
	const int64_t high = narrow ? nominal->high : type->high;
	int64_t next = narrow ? nominal->low : type->low;                              /* the first value that hasn't been in a choice so far */
	bool all = next > high;
	qsort(t->scratch, (size_t)count, sizeof *t->scratch, by_low);
	for (int i = 0; i < count; i++) {
		const tree *c = t->scratch[i], *last = i ? t->scratch[i - 1] : NULL;
		if (last && c->low <= last->high) {
			const tree *later = c->at > last->at ? c : last, *earlier = later == c ? last : c;
			ada_complain(t, first(later), "There is a \"when\" for %s in line %d already.", shown_range(t, type, c->low, least(c->high, last->high)),
			             first(earlier)->line);
			return;
		}
		if (all || c->low < next || c->high > high) {
			ada_complain(t, first(c), "%s can't be here: %.70s is %s.", shown_range(t, type, c->low, c->high), who,
			             shown_range(t, type, narrow ? nominal->low : type->low, high));
			return;
		}
		if (c->low > next && !others) break;
		all = c->high == high;
		if (!all) next = c->high + 1;
	}
	if (others) return;
	if (type->kind == TYPE_NUMBER) { ada_complain(t, n->at, "This number has no type, so there has to be a \"when others\" for the rest."); return; }
	if (all) return;
	int64_t end = high;
	for (int i = count; i-- > 0; ) if (t->scratch[i]->low > next) end = t->scratch[i]->low - 1;
	ada_complain(t, n->at, "There is no \"when\" for %s. \"when others\" is for the rest.", shown_range(t, type, next, end));
}

static void case_statement(translator *t, tree *n)
{
	const ada_type *type = own_type(t, n->a);
	const tree *others = NULL;
	if (!value(t, n->a, type) || !settled(t, n->a)) return;
	type = n->a->type;
	for (tree *when = n->b; when && !t->failed; when = when->next)
		for (tree *c = when->a; c && !t->failed; c = c->next) {
			if (others) ada_complain(t, others->at, "\"others\" is for all the rest, so it comes last.");
			else if (c->kind == TREE_OTHERS && (c != when->a || c->next)) ada_complain(t, c->at, "\"others\" stands alone after its \"when\".");
			else if (c->kind == TREE_OTHERS) others = c, when->flag = true;
			else if (c->kind == TREE_SUBTYPE) {
				const ada_subtype *is = subtype(t, c, false);
				if (!is) return;
				c->type = is->type;
				if (!fits(c->type, type)) wrong_type(t, c, type);
				c->known = true, c->low = is->low, c->high = is->high;
			}
			else if (ranged(t, c, type) && !c->known) ada_complain(t, first(c), "After \"when\" is what is known before the program runs.");
		}
	if (t->failed) return;
	int count = 0;
	for (tree *when = n->b; when; when = when->next)
		for (tree *c = when->a; c; c = c->next)
			if (c->kind != TREE_OTHERS && c->low <= c->high) t->scratch[count++] = c;
	cover(t, n, count, others);
	for (tree *when = n->b; when && !t->failed; when = when->next) statements(t, when->b);
}

/* for: the counter has the type of its range, and that is Integer if this has none. 3.6 (18) and 5.5 */
static void loop(translator *t, tree *n)
{
	const scope outside = enter(t);
	if (n->at->kind == WORD_while) {
		if (!value_of(t, n->a, t->truth)) return;
	} else if (n->at->kind == WORD_for) {
		tree *range = n->b;
		entity *e = n->a->is = declare(t, n->a->at, (entity){ .kind = IS_COUNTER, .begun = true });
		if (range->kind == TREE_SUBTYPE) {
			const ada_subtype *is = subtype(t, range, true);
			if (!is) return;
			e->subtype = *is;
		} else {
			const ada_type *type = ranged_type(t, range);
			if (range->kind != TREE_RANGE && !type_named(t, range) && !(range->kind == TREE_ATTRIBUTE && attribute_called(range->name) == RANGE)) {
				if (value(t, range, type)) ada_complain(t, first(range), "This has to be a range or a type. One value alone is not enough.");
				return;
			}
			if (!type || type == t->number) type = t->integer;
			if (!ranged(t, range, type)) return;
			const ada_subtype *named = type_named(t, range->kind == TREE_ATTRIBUTE ? range->a : range);
			e->subtype = (ada_subtype){ type, most(range->low, type->low), least(range->high, type->high), named ? named->name : type->name, range->known };
		}
		e->begun = false;
	}
	t->loops[t->loop_count++] = n;
	statements(t, n->c);
	t->loop_count--;
	leave(t, outside);
}

static void exit_statement(translator *t, tree *n)
{
	if (!t->loop_count) {
		ada_complain(t, n->at, "There is no loop around this \"exit\".");
		return;
	}
	n->to = t->loops[t->loop_count - 1];
	if (n->name) {
		const meaning m = mean(t, n->name->text, 0, (wish){ NULL, false });
		int i = t->loop_count;
		if (!m.count) { unknown(t, n->name, 0); return; }
		if (m.is->kind != IS_LOOP || m.is->loop->kind != TREE_LOOP) {
			ada_complain(t, n->name, "%.70s is %s, and no loop.", m.is->name, what(m.is));
			return;
		}
		while (i > 0 && t->loops[i - 1] != m.is->loop) i--;
		if (!i) { ada_complain(t, n->name, "The loop %.70s is not around this \"exit\".", m.is->name); return; }
		n->to = m.is->loop;
	}
	if (n->a) value_of(t, n->a, t->truth);
}

static void block(translator *t, tree *n)
{
	const scope outside = enter(t);
	declarations(t, n->a);
	declare_names(t, n->b);
	statements(t, n->b);
	leave(t, outside);
}

/* The name of a loop or a block has to mean this one where it stands: 5.1 (10). In a loop whose counter has the same name it doesn't. */
static void can_be_called(translator *t, const tree *n)
{
	const entity *e = mean(t, n->name->text, 0, (wish){ NULL, false }).is;
	if (e != n->is) ada_complain(t, n->name, "%.70s is %s here, so this needs another name.", e->name, what(e));
}

static void statement(translator *t, tree *n)
{
	const entity *e;
	if (n->is) can_be_called(t, n);
	switch (n->kind) {
	case TREE_ASSIGN: assignment(t, n); break;
	case TREE_CALL: call(t, n); break;
	case TREE_IF:
		for (tree *arm = n->a; arm && !t->failed; arm = arm->next)
			if (value_of(t, arm->a, t->truth)) statements(t, arm->b);
		statements(t, n->b);
		break;
	case TREE_CASE: case_statement(t, n); break;
	case TREE_LOOP: loop(t, n); break;
	case TREE_BLOCK: block(t, n); break;
	case TREE_EXIT: exit_statement(t, n); break;
	case TREE_RAISE:
		if (!is_name(n->a)) { ada_complain(t, first(n->a), "\"raise\" takes the name of an exception."); break; }
		if ((e = resolve(t, n->a, (wish){ NULL, false })) && e->kind != IS_EXCEPTION)
			ada_complain(t, last_name(n->a), "%.70s is %s, and no exception.", e->name, what(e));
		break;
	default: break;
	}
}

static void statements(translator *t, tree *n)
{
	for (; n && !t->failed; n = n->next) statement(t, n);
}

/* A program can't have the name of a package that is there already. These are the ones without a point in it. */
static void check_name(translator *t, const word *name)
{
	const char *const taken[] = { package_name(t, t->own ? OWN : WHALEY), "Ada", "Interfaces", "System" };
	for (size_t i = 0; i < sizeof taken / sizeof *taken; i++)
		if (ada_same(name->text, taken[i])) ada_complain(t, name, "%.70s is a package, and the program needs another name.", taken[i]);
}

void ada_check(translator *t, tree *program)
{
	begin(t);
	for (tree *n = program->a; n && !t->failed; n = n->next) clause(t, n);
	check_name(t, program->name);
	program->is = declare(t, program->name, (entity){ .kind = IS_PROGRAM });
	enter(t);
	declarations(t, program->b);
	declare_names(t, program->c);
	statements(t, program->c);
}

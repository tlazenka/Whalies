/*
 * The translator, second step: makes a tree of the words (see ada_tree.h). Each function takes the words of one rule of the Ada Reference
 * Manual, and leaves off at the first one that doesn't belong to it any more. After a complaint only the end of the program comes, so
 * all of them come to an end, too.
 */
#include "ada_tree.h"

#include <string.h>

/* ---- words ---- */

static const word *here(const translator *t) { return &t->words[t->next]; }
static bool is_here(const translator *t, word_kind kind) { return here(t)->kind == kind; }

/* Goes on to the word after it. Nothing comes after the end. */
static const word *take(translator *t)
{
	const word *w = here(t);
	if (w->kind != WORD_END) t->next++;
	return w;
}

static bool accept(translator *t, word_kind kind)
{
	if (!is_here(t, kind)) return false;
	take(t);
	return true;
}

/* ---- what is missing, and what isn't in this part of Ada ---- */

/* These words have no place at all in this part. */
static bool is_beyond(word_kind kind)
{
	switch (kind) {
	case WORD_abort: case WORD_abstract: case WORD_accept: case WORD_access: case WORD_aliased: case WORD_all: case WORD_array: case WORD_at:
	case WORD_body: case WORD_delay: case WORD_delta: case WORD_digits: case WORD_do: case WORD_entry: case WORD_exception:
	case WORD_function: case WORD_generic: case WORD_goto: case WORD_interface: case WORD_limited: case WORD_new: case WORD_of: case WORD_out:
	case WORD_overriding: case WORD_package: case WORD_parallel: case WORD_pragma: case WORD_private: case WORD_protected:
	case WORD_record: case WORD_renames: case WORD_requeue: case WORD_select: case WORD_separate: case WORD_some:
	case WORD_synchronized: case WORD_tagged: case WORD_task: case WORD_terminate: case WORD_until: return true;
	default: return false;
	}
}

/* Ada has this here, but the translator doesn't take it. */
static bool not_taken(translator *t, const word *at)
{
	return ada_complain(t, at, is_beyond(at->kind) ? "%s is not in this part of Ada." : "%s can't be here in this part of Ada.", ada_shown(t, at));
}

/* Something should be here, and isn't. */
static bool missing(translator *t, const char *what)
{
	const word *w = here(t);
	if (is_beyond(w->kind) || w->kind == WORD_with) return not_taken(t, w);
	if (t->next == 0) return ada_complain(t, w, "%s is missing before %s.", what, ada_shown(t, w));
	return ada_complain_after(t, w - 1, "%s is missing here, before %s.", what, ada_shown(t, w));
}

static bool expect(translator *t, word_kind kind)
{
	char what[40] = "\"";
	if (accept(t, kind)) return true;
	if (is_here(t, SIGN_BECOMES)) return ada_complain(t, here(t), "\":=\" gives a variable a value. \"=\" compares two values.");
	if (is_here(t, SIGN_ARROW)) return ada_complain(t, here(t), "\"=>\" can't be here. \">=\" is for a value that is greater or equal.");
	if (is_here(t, WORD_do) && kind == WORD_loop) return ada_complain(t, here(t), "In Ada this word is \"loop\", and not \"do\".");
	strcat(strcat(what, ada_word_name(kind)), "\"");
	return missing(t, what);
}

static const word *expect_name(translator *t)
{
	const word *w = here(t);
	if (w->kind == WORD_NAME) return take(t);
	if (w->kind > SIGN_LABEL) ada_complain(t, w, "%s is a reserved word, and can't be a name.", ada_shown(t, w));
	else missing(t, "A name");
	return w;
}

/* What begins here is in everything that has begun before, and that can't be too much. The one who calls this has to go up again. */
static bool go_down(translator *t)
{
	if (++t->deep <= DEEPEST) return true;
	return ada_complain(t, here(t), "This is in %d others. That is too deep for the translator.", DEEPEST);
}

static void go_up(translator *t) { t->deep--; }

/* ---- trees ---- */

/* A tree is one deeper than the deepest of the lists in it. */
static void deepen(translator *t, tree *n, const tree *list)
{
	for (; list; list = list->next)
		if (list->deep >= n->deep) n->deep = list->deep + 1;
	if (n->deep > DEEPEST) ada_complain(t, n->at, "This is in %d others. That is too deep for the translator.", DEEPEST);
}

static tree *grow(translator *t, tree_kind kind, const word *at, tree *a, tree *b)
{
	tree *n = t->tree_count < t->tree_room ? &t->trees[t->tree_count++] : &t->spare;
	*n = (tree){ .kind = kind, .at = at, .a = a, .b = b, .deep = 1 };
	deepen(t, n, a);
	deepen(t, n, b);
	return n;
}

/* Puts another one at the end of a list. */
static tree **append(tree **end, tree *n)
{
	*end = n;
	return &n->next;
}

/* ---- values: 4.4 ---- */

static tree *expression(translator *t);

/* if a then b elsif ... else c, without the brackets around it: 4.5.7 */
static tree *choice(translator *t)
{
	const word *at = take(t);                              /* if, or elsif */
	tree *a = expression(t), *b = NULL;
	if (expect(t, WORD_then)) b = expression(t);
	tree *n = grow(t, TREE_CHOICE, at, a, b);
	if (is_here(t, WORD_elsif)) {
		if (go_down(t)) n->c = choice(t);
		go_up(t);
	} else if (accept(t, WORD_else)) {
		n->c = expression(t);
	}
	deepen(t, n, n->c);
	return n;
}

/* What is in brackets: a value, or an `if`, which needs brackets around it, but not more than these */
static tree *in_brackets(translator *t)
{
	tree *n = NULL;
	if (go_down(t)) n = is_here(t, WORD_if) ? choice(t) : expression(t);
	go_up(t);
	return n;
}

/* name => value, value, ... and the bracket after it */
static tree *arguments(translator *t)
{
	tree *first = NULL, **end = &first;
	do {
		if (is_here(t, WORD_NAME) && here(t)[1].kind == SIGN_ARROW) {
			const word *name = take(t);
			take(t);
			end = append(end, grow(t, TREE_NAMED, name, expression(t), NULL));
		} else {
			end = append(end, in_brackets(t));
		}
		if (is_here(t, SIGN_TO)) not_taken(t, here(t));
	} while (accept(t, SIGN_COMMA));
	expect(t, SIGN_CLOSE);
	return first;
}

/* a name, and whatever is behind it: .name, 'attribute, '(value) or (values). 4.1 */
static tree *name(translator *t)
{
	const word *at = expect_name(t);
	tree *n = grow(t, TREE_NAME, at, NULL, NULL);
	n->name = at;
	for (;;) {
		at = here(t);
		if (accept(t, SIGN_POINT)) {
			if (is_here(t, WORD_TEXT)) { not_taken(t, at); return n; }
			const word *selected = expect_name(t);
			n = grow(t, TREE_SELECTED, at, n, NULL);
			n->name = selected;
		} else if (accept(t, SIGN_TICK)) {
			if (accept(t, SIGN_OPEN)) {
				n = grow(t, TREE_QUALIFIED, at, n, arguments(t));
			} else {
				const word *attribute = is_here(t, WORD_range) ? take(t) : expect_name(t);
				n = grow(t, TREE_ATTRIBUTE, at, n, accept(t, SIGN_OPEN) ? arguments(t) : NULL);
				n->name = attribute;
			}
		} else if (accept(t, SIGN_OPEN)) {
			n = grow(t, TREE_APPLY, at, n, arguments(t));
		} else {
			return n;
		}
	}
}

static tree *primary(translator *t)
{
	const word *at = here(t);
	tree *n;
	switch (at->kind) {
	case WORD_NAME: return name(t);
	case WORD_NUMBER: n = grow(t, TREE_NUMBER, take(t), NULL, NULL); break;
	case WORD_TEXT: n = grow(t, TREE_TEXT, take(t), NULL, NULL); break;
	case SIGN_OPEN:
		take(t);
		n = grow(t, TREE_PAREN, at, in_brackets(t), NULL);
		if (is_here(t, SIGN_COMMA) || is_here(t, SIGN_ARROW) || is_here(t, SIGN_BAR))
			ada_complain(t, here(t), "Several values in brackets, such as (1, 2, 3), are not in this part of Ada.");
		expect(t, SIGN_CLOSE);
		break;
	case SIGN_PLUS: case SIGN_MINUS: case WORD_not: case WORD_abs:
		ada_complain(t, at, "%s needs brackets after another operator, such as 2 * (-3).", ada_shown(t, at));
		return grow(t, TREE_NUMBER, at, NULL, NULL);
	case WORD_if:
		ada_complain(t, at, "\"if\" needs brackets where a value is: (if Coins = 0 then 1 else 2).");
		return grow(t, TREE_NUMBER, at, NULL, NULL);
	case WORD_null: case WORD_case: case WORD_for: case WORD_raise: case WORD_declare:
		not_taken(t, at);
		return grow(t, TREE_NUMBER, at, NULL, NULL);
	default:
		missing(t, "A value");
		return grow(t, TREE_NUMBER, at, NULL, NULL);
	}
	if (is_here(t, SIGN_TICK)) ada_complain(t, here(t), "A name has to be before a '. Integer'Image (1 + 2) is for a value without one.");
	return n;
}

static tree *factor(translator *t)
{
	const word *at = here(t);
	if (accept(t, WORD_abs) || accept(t, WORD_not)) return grow(t, TREE_UNARY, at, primary(t), NULL);
	tree *n = primary(t);
	at = here(t);
	if (!accept(t, SIGN_POWER)) return n;
	n = grow(t, TREE_BINARY, at, n, primary(t));
	if (is_here(t, SIGN_POWER)) ada_complain(t, here(t), "Two \"**\" after one another need brackets, such as (2 ** 3) ** 2.");
	return n;
}

static tree *term(translator *t)
{
	tree *n = factor(t);
	for (;;) {
		const word *at = here(t);
		if (!accept(t, SIGN_TIMES) && !accept(t, SIGN_OVER) && !accept(t, WORD_mod) && !accept(t, WORD_rem)) return n;
		n = grow(t, TREE_BINARY, at, n, factor(t));
	}
}

/* A sign at the beginning is for all of the first term: -7 / 2 is -(7 / 2). */
static tree *simple(translator *t)
{
	const word *at = here(t);
	tree *n = accept(t, SIGN_MINUS) || accept(t, SIGN_PLUS) ? grow(t, TREE_UNARY, at, term(t), NULL) : term(t);
	for (;;) {
		at = here(t);
		if (!accept(t, SIGN_PLUS) && !accept(t, SIGN_MINUS) && !accept(t, SIGN_JOIN)) return n;
		n = grow(t, TREE_BINARY, at, n, term(t));
	}
}

/* low .. high, or something else that has a range: T'Range, or a type */
static tree *range(translator *t)
{
	tree *n = simple(t);
	const word *at = here(t);
	return accept(t, SIGN_TO) ? grow(t, TREE_RANGE, at, n, simple(t)) : n;
}

/* As for a loop, or in the choices of a case: there can be a type before the range, too. 3.6.1 */
static tree *ranged(translator *t)
{
	tree *n = range(t);
	const word *at = here(t);
	return accept(t, WORD_range) ? grow(t, TREE_SUBTYPE, at, n, range(t)) : n;
}

static bool compares(word_kind kind) { return kind >= SIGN_EQUAL && kind <= SIGN_GREATER_EQUAL; }

static tree *relation(translator *t)
{
	tree *n = simple(t);
	const word *at = here(t);
	if (compares(at->kind)) {
		take(t);
		n = grow(t, TREE_BINARY, at, n, simple(t));
		if (compares(here(t)->kind)) ada_complain(t, here(t), "Only two values can be compared at a time. \"and\" joins two conditions.");
		return n;
	}
	const bool opposite = is_here(t, WORD_not) && at[1].kind == WORD_in;
	if (opposite) take(t);
	if (!accept(t, WORD_in)) return n;
	tree *first = NULL, **end = &first;
	do end = append(end, range(t)); while (accept(t, SIGN_BAR));
	n = grow(t, TREE_IN, at, n, first);
	n->flag = opposite;
	if (is_here(t, WORD_in) || is_here(t, WORD_not) || compares(here(t)->kind))
		ada_complain(t, here(t), "%s after \"in\" needs brackets, such as (A in B) = C.", ada_shown(t, here(t)));
	return n;
}

static tree *expression(translator *t)
{
	tree *n = relation(t);
	const word *last = NULL;
	bool last_short = false;
	for (;;) {
		const word *at = here(t);
		if (!accept(t, WORD_and) && !accept(t, WORD_or) && !accept(t, WORD_xor)) return n;
		const bool is_short = (at->kind == WORD_and && accept(t, WORD_then)) || (at->kind == WORD_or && accept(t, WORD_else));
		if (last && (last->kind != at->kind || last_short != is_short)) {
			ada_complain(t, at, last->kind != at->kind ? "%s after %s needs brackets, such as (A and B) or C."
			                                           : "%s with and without its second word needs brackets, such as (A and B) and then C.",
			             ada_shown(t, at), ada_shown(t, last));
			return n;
		}
		last = at;
		last_short = is_short;
		n = grow(t, is_short ? TREE_SHORT : TREE_BINARY, at, n, relation(t));
	}
}

/* ---- declarations: 3.1 ---- */

/* A type, and perhaps a range of it: 3.2.2 */
static tree *subtype(translator *t)
{
	const word *at = here(t);
	if (at->kind != WORD_NAME) {
		if (at->kind == WORD_not) not_taken(t, at);
		else missing(t, "A type");
	}
	tree *n = name(t);
	at = here(t);
	return accept(t, WORD_range) ? grow(t, TREE_SUBTYPE, at, n, range(t)) : n;
}

/* A type that everybody knows, also by its name in C. Or NULL */
static const char *usual_type(const word *w)
{
	static const char *const usual[][2] = {
		{ "Integer", "Integer" }, { "Natural", "Natural" }, { "Positive", "Positive" }, { "Boolean", "Boolean" }, { "int", "Integer" }, { "bool", "Boolean" },
	};
	for (size_t i = 0; i < sizeof usual / sizeof *usual; i++)
		if (ada_same(w->text, usual[i][0])) return usual[i][1];
	return NULL;
}

/* Taps, Coins_Before : constant Natural := 0; */
static tree *object(translator *t)
{
	const word *at = here(t);
	tree *names = NULL, **end = &names;
	do end = append(end, grow(t, TREE_NAME, expect_name(t), NULL, NULL)); while (accept(t, SIGN_COMMA));
	if (is_here(t, WORD_NAME) && usual_type(at))
		ada_complain(t, at, "The name of a variable comes before its type, with a colon between them: %.70s : %s", here(t)->text, usual_type(at));
	if (is_here(t, SIGN_BECOMES) || is_here(t, SIGN_OPEN) || is_here(t, SIGN_SEMICOLON) || is_here(t, SIGN_POINT))
		ada_complain(t, at, "Statements are after \"begin\", and declarations before it. This is a statement.");
	expect(t, SIGN_COLON);
	const bool constant = accept(t, WORD_constant);
	tree *n = grow(t, TREE_OBJECT, at, names, constant && is_here(t, SIGN_BECOMES) ? NULL : subtype(t));
	n->flag = constant;
	if (is_here(t, SIGN_EQUAL)) ada_complain(t, here(t), "\":=\" gives a variable a value. \"=\" compares two values.");
	if (accept(t, SIGN_BECOMES)) deepen(t, n, n->c = expression(t));
	expect(t, SIGN_SEMICOLON);
	return n;
}

/* type Side is (Left, Right); or type Tile is range 0 .. 40; */
static tree *type(translator *t)
{
	tree *n = grow(t, TREE_TYPE, take(t), NULL, NULL);
	n->name = expect_name(t);
	if (is_here(t, SIGN_OPEN) || is_here(t, SIGN_SEMICOLON)) ada_complain(t, here(t), "Only \"is\" comes after the name of a type in this part of Ada.");
	expect(t, WORD_is);
	if (accept(t, SIGN_OPEN)) {
		tree **end = &n->a;
		do end = append(end, grow(t, TREE_NAME, expect_name(t), NULL, NULL)); while (accept(t, SIGN_COMMA));
		expect(t, SIGN_CLOSE);
	} else if (accept(t, WORD_range)) {
		deepen(t, n, n->b = range(t));
	} else if (is_here(t, WORD_mod) || is_here(t, WORD_not) || is_here(t, WORD_null)) {
		not_taken(t, here(t));
	} else {
		missing(t, "\"range\", or a list of names in brackets,");
	}
	expect(t, SIGN_SEMICOLON);
	return n;
}

/* subtype Tile is Natural range 0 .. 40; */
static tree *new_subtype(translator *t)
{
	const word *at = take(t), *is = expect_name(t);
	expect(t, WORD_is);
	tree *n = grow(t, TREE_NEW_SUBTYPE, at, subtype(t), NULL);
	n->name = is;
	expect(t, SIGN_SEMICOLON);
	return n;
}

/* with Whaley, Ada.Text_IO; and the same with use */
static tree *clause(translator *t)
{
	const word *at = take(t);
	tree *names = NULL, **end = &names;
	if (at->kind == WORD_use && (is_here(t, WORD_type) || is_here(t, WORD_all))) not_taken(t, here(t));
	do end = append(end, name(t)); while (accept(t, SIGN_COMMA));
	expect(t, SIGN_SEMICOLON);
	return grow(t, at->kind == WORD_use ? TREE_USE : TREE_WITH, at, names, NULL);
}

static tree *declarations(translator *t)
{
	tree *first = NULL, **end = &first;
	for (;;)
		switch (here(t)->kind) {
		case WORD_NAME: end = append(end, object(t)); break;
		case WORD_type: end = append(end, type(t)); break;
		case WORD_subtype: end = append(end, new_subtype(t)); break;
		case WORD_use: end = append(end, clause(t)); break;
		case WORD_procedure:
			ada_complain(t, here(t), "\"procedure\" is only for the program itself in this part of Ada.");
			return first;
		case WORD_for: case WORD_not: case WORD_null:
			not_taken(t, here(t));
			return first;
		case WORD_if: case WORD_case: case WORD_loop: case WORD_while: case WORD_exit: case WORD_return: case WORD_raise:
			if (here(t)[1].kind == SIGN_COLON) expect_name(t);
			else ada_complain(t, here(t), "Statements are after \"begin\", and declarations before it. This is a statement.");
			return first;
		default: return first;
		}
}

/* ---- statements: 5.1 ---- */

static tree *statement(translator *t);

/* As many as there are until a word comes that belongs to what is around them */
static tree *statements(translator *t)
{
	tree *first = NULL, **end = &first;
	for (;;)
		switch (here(t)->kind) {
		case WORD_end: case WORD_else: case WORD_elsif: case WORD_when: case WORD_END:
			if (!first && !t->failed) missing(t, "A statement, such as null;");
			return first;
		case WORD_exception:
			ada_complain(t, here(t), "Handlers, which are after \"exception\", are not in this part of Ada.");
			return first;
		default:
			end = append(end, statement(t));
		}
}

/* At the end of a loop or a block is its name, if it has one. */
static void end_name(translator *t, const tree *n, const char *what)
{
	const word *w = here(t);
	if (n->name && !(w->kind == WORD_NAME && ada_same(w->text, n->name->text)))
		ada_complain(t, w, "This %s is called %.70s, and needs that name at its end.", what, n->name->text);
	else if (!n->name && w->kind == WORD_NAME)
		ada_complain(t, w, "The %s in line %d has no name, so it ends with \"%s;\".", what, n->at->line, n->kind == TREE_LOOP ? "end loop" : "end");
	accept(t, WORD_NAME);
}

/* end if; end case; end loop; */
static void ending(translator *t, tree *n, word_kind kind)
{
	const word *w = here(t);
	n->end = w;
	if (n->kind == TREE_IF && n->b && n->b->kind == TREE_IF && n->b->at[-1].kind == WORD_else && !(w->kind == WORD_end && w[1].kind == kind)) {
		ada_complain(t, n->b->at, "This begins another \"if\", and both need an \"end if;\". \"elsif\" goes on with the first one.");
		return;
	}
	if (!accept(t, WORD_end) || !accept(t, kind)) {
		ada_complain(t, w, "The %s in line %d ends with \"end %s;\", and here is %s.", ada_shown(t, n->at), n->at->line, ada_word_name(kind),
		             w->kind == WORD_end ? "another end" : ada_shown(t, w));
		return;
	}
	if (kind == WORD_loop) end_name(t, n, "loop");
	expect(t, SIGN_SEMICOLON);
}

static tree *if_statement(translator *t)
{
	tree *n = grow(t, TREE_IF, here(t), NULL, NULL), **end = &n->a;
	do {
		const word *at = take(t);                      /* if, or elsif */
		tree *condition = expression(t);
		expect(t, WORD_then);
		tree *arm = grow(t, TREE_ARM, at, condition, statements(t));
		arm->end = here(t);
		end = append(end, arm);
	} while (is_here(t, WORD_elsif));
	if (accept(t, WORD_else)) n->b = statements(t);
	ending(t, n, WORD_if);
	deepen(t, n, n->a);
	deepen(t, n, n->b);
	return n;
}

static tree *case_statement(translator *t)
{
	const word *at = take(t);
	tree *n = grow(t, TREE_CASE, at, expression(t), NULL), **end = &n->b;
	expect(t, WORD_is);
	if (!is_here(t, WORD_when)) missing(t, "\"when\"");
	while (is_here(t, WORD_when)) {
		tree *choices = NULL, **last = &choices;
		at = take(t);
		do last = append(last, is_here(t, WORD_others) ? grow(t, TREE_OTHERS, take(t), NULL, NULL) : ranged(t)); while (accept(t, SIGN_BAR));
		if (!accept(t, SIGN_ARROW)) missing(t, "\"=>\"");
		tree *when = grow(t, TREE_WHEN, at, choices, statements(t));
		when->end = here(t);
		end = append(end, when);
	}
	ending(t, n, WORD_case);
	deepen(t, n, n->b);
	return n;
}

static tree *loop(translator *t, const word *name)
{
	const word *at = here(t);
	tree *n = grow(t, TREE_LOOP, at, NULL, NULL);
	n->name = name;
	if (accept(t, WORD_while)) {
		n->a = expression(t);
	} else if (accept(t, WORD_for)) {
		n->a = grow(t, TREE_NAME, expect_name(t), NULL, NULL);
		expect(t, WORD_in);
		n->flag = accept(t, WORD_reverse);
		n->b = ranged(t);
		if (is_here(t, WORD_when)) not_taken(t, here(t));
	}
	expect(t, WORD_loop);
	n->c = statements(t);
	ending(t, n, WORD_loop);
	deepen(t, n, n->a);
	deepen(t, n, n->b);
	deepen(t, n, n->c);
	return n;
}

static tree *block(translator *t, const word *name)
{
	const word *at = here(t);
	tree *declared = accept(t, WORD_declare) ? declarations(t) : NULL;
	expect(t, WORD_begin);
	tree *n = grow(t, TREE_BLOCK, at, declared, statements(t));
	n->name = name;
	n->end = here(t);
	expect(t, WORD_end);
	end_name(t, n, "block");
	expect(t, SIGN_SEMICOLON);
	return n;
}

/* A name with a colon is for a loop or a block. Any other begins an assignment, or is that of a procedure. */
static tree *begins_with_name(translator *t)
{
	const word *at = here(t);
	if (ada_same(at->text, "elseif") || ada_same(at->text, "elif")) ada_complain(t, at, "In Ada this word is \"elsif\", and not \"%s\".", at->text);
	if (at[1].kind == SIGN_ARROW) {
		ada_complain(t, at, ada_same(at->text, "default") ? "\"when others\" is for the rest in Ada, and not \"%s\"." : "\"when\" is missing before %.70s.", at->text);
	}
	if (at[1].kind == SIGN_COLON) {
		take(t);
		take(t);
		switch (here(t)->kind) {
		case WORD_loop: case WORD_while: case WORD_for: return loop(t, at);
		case WORD_declare: case WORD_begin: return block(t, at);
		default: ada_complain(t, at, "Declarations are before \"begin\", and only a loop or a block has a name here."); break;
		}
	}
	tree *a = name(t), *n;
	at = here(t);
	if (compares(at->kind)) ada_complain(t, at, "\":=\" gives a variable a value. %s compares two values.", ada_shown(t, at));
	if (at->kind == SIGN_COMMA) ada_complain(t, at, "Declarations are before \"begin\".");
	if ((at->kind == SIGN_PLUS || at->kind == SIGN_MINUS || at->kind == SIGN_TIMES) && (at[1].kind == SIGN_EQUAL || at[1].kind == at->kind))
		ada_complain(t, at, "\":=\" gives a variable a value, as in %.70s := %.70s %s 1;", a->name->text, a->name->text, ada_word_name(at->kind));
	if (a->kind != TREE_APPLY && at->line == at[-1].line && (at->kind == WORD_NUMBER || at->kind == WORD_TEXT || (at->kind == WORD_NAME && at[1].kind == SIGN_SEMICOLON)))
		ada_complain_after(t, at - 1, "\";\" is missing here, or brackets around %s.", ada_shown(t, at));
	if (accept(t, SIGN_BECOMES)) n = grow(t, TREE_ASSIGN, at, a, expression(t));
	else n = grow(t, TREE_CALL, a->at, a, NULL);
	expect(t, SIGN_SEMICOLON);
	return n;
}

static tree *exit_statement(translator *t)
{
	const word *at = take(t);
	tree *n = grow(t, TREE_EXIT, at, NULL, NULL);
	if (is_here(t, WORD_NAME)) n->name = take(t);
	if (is_here(t, WORD_if)) ada_complain(t, here(t), "\"when\" is for the condition of an \"exit\", and not \"if\".");
	if (accept(t, WORD_when)) deepen(t, n, n->a = expression(t));
	expect(t, SIGN_SEMICOLON);
	return n;
}

static tree *statement(translator *t)
{
	const word *at = here(t);
	tree *n = &t->spare;
	if (!go_down(t)) { go_up(t); return n; }
	switch (at->kind) {
	case WORD_NAME: n = begins_with_name(t); break;
	case WORD_if: n = if_statement(t); break;
	case WORD_case: n = case_statement(t); break;
	case WORD_loop: case WORD_while: case WORD_for: n = loop(t, NULL); break;
	case WORD_declare: case WORD_begin: n = block(t, NULL); break;
	case WORD_exit: n = exit_statement(t); break;
	case WORD_null:
		n = grow(t, TREE_NULL, take(t), NULL, NULL);
		expect(t, SIGN_SEMICOLON);
		break;
	case WORD_return:
		n = grow(t, TREE_RETURN, take(t), NULL, NULL);
		if (!is_here(t, SIGN_SEMICOLON) && here(t)->line == at->line) ada_complain(t, here(t), "A \"return\" from a procedure has no value.");
		expect(t, SIGN_SEMICOLON);
		break;
	case WORD_raise:
		take(t);
		if (is_here(t, SIGN_SEMICOLON)) ada_complain(t, at, "\"raise\" needs an exception. Only a handler can do without.");
		n = grow(t, TREE_RAISE, at, name(t), NULL);
		if (is_here(t, WORD_with)) ada_complain(t, here(t), "A text for an exception is not in this part of Ada.");
		expect(t, SIGN_SEMICOLON);
		break;
	case SIGN_LABEL: not_taken(t, at); break;
	case WORD_type: case WORD_subtype: case WORD_use: case WORD_procedure:
		ada_complain(t, at, "Declarations are before \"begin\".");
		break;
	default:
		if (is_beyond(at->kind) || at->kind == WORD_with) not_taken(t, at);
		else if (at->kind == SIGN_SEMICOLON) ada_complain(t, at, "\";\" ends a statement, and there is none here. \"null;\" is one that does nothing.");
		else if (at->kind == WORD_others) ada_complain(t, at, "\"when\" is missing before \"others\".");
		else ada_complain(t, at, "No statement begins with %s.", ada_shown(t, at));
	}
	go_up(t);
	return n;
}

/* ---- the program: 10.1.1 ---- */

tree *ada_parse(translator *t)
{
	tree *context = NULL, **end = &context;
	while (is_here(t, WORD_with) || is_here(t, WORD_use)) end = append(end, clause(t));
	const word *at = here(t);
	if (at->kind == WORD_END) ada_complain(t, at, "There is no program here. It begins with \"procedure\" and a name.");
	else if (at->kind != WORD_procedure && !is_beyond(at->kind)) ada_complain(t, at, "A program begins with \"procedure\" and a name. Its statements are after \"begin\".");
	expect(t, WORD_procedure);
	const word *is = expect_name(t);
	if (is_here(t, SIGN_OPEN) || is_here(t, SIGN_POINT)) ada_complain(t, here(t), "A program is a procedure with a simple name, and takes nothing.");
	expect(t, WORD_is);
	if (is_here(t, WORD_null)) not_taken(t, here(t));
	if (is_here(t, SIGN_SEMICOLON)) ada_complain(t, here(t), "There is no \";\" after \"is\".");
	tree *declared = declarations(t);
	expect(t, WORD_begin);
	tree *n = grow(t, TREE_PROGRAM, at, context, declared);
	n->name = is;
	n->c = statements(t);
	deepen(t, n, n->c);
	n->end = here(t);
	expect(t, WORD_end);
	if (is_here(t, WORD_NAME)) end_name(t, n, "procedure");
	expect(t, SIGN_SEMICOLON);
	if (!is_here(t, WORD_END)) ada_complain(t, here(t), "In this part of Ada the program is one procedure, and nothing comes after it.");
	return n;
}

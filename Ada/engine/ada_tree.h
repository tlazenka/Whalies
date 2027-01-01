/*
 * What the files of the translator have in common, and nobody else needs (see translator.h): the words of a program, the tree that they
 * make, types, and what the names in it stand for.
 *
 * Each file does one step: ada_scan.c cuts the program into words, ada_parse.c makes a tree of them, ada_check.c finds out what the names
 * and types in it are, and ada_punch.c writes the cards.
 */
#ifndef ADA_TREE_H
#define ADA_TREE_H

#include "inside.h"
#include "translator.h"

/* ---- words ---- */

/* The reserved words: Ada Reference Manual, 2.9 */
#define RESERVED_WORDS(X) \
	X(abort) X(abs) X(abstract) X(accept) X(access) X(aliased) X(all) X(and) X(array) X(at) X(begin) X(body) X(case) X(constant) \
	X(declare) X(delay) X(delta) X(digits) X(do) X(else) X(elsif) X(end) X(entry) X(exception) X(exit) X(for) X(function) X(generic) \
	X(goto) X(if) X(in) X(interface) X(is) X(limited) X(loop) X(mod) X(new) X(not) X(null) X(of) X(or) X(others) X(out) \
	X(overriding) X(package) X(parallel) X(pragma) X(private) X(procedure) X(protected) X(raise) X(range) X(record) X(rem) \
	X(renames) X(requeue) X(return) X(reverse) X(select) X(separate) X(some) X(subtype) X(synchronized) X(tagged) X(task) \
	X(terminate) X(then) X(type) X(until) X(use) X(when) X(while) X(with) X(xor)

/* And the signs */
#define SIGNS(X) \
	X(SEMICOLON, ";") X(COLON, ":") X(COMMA, ",") X(POINT, ".") X(TICK, "'") X(OPEN, "(") X(CLOSE, ")") X(BECOMES, ":=") X(ARROW, "=>") \
	X(TO, "..") X(EQUAL, "=") X(NOT_EQUAL, "/=") X(LESS, "<") X(LESS_EQUAL, "<=") X(GREATER, ">") X(GREATER_EQUAL, ">=") X(PLUS, "+") \
	X(MINUS, "-") X(TIMES, "*") X(OVER, "/") X(POWER, "**") X(JOIN, "&") X(BAR, "|") X(LABEL, "<<")

typedef enum {
	WORD_END, WORD_NAME, WORD_NUMBER, WORD_TEXT,
#define X(sign, text) SIGN_##sign,
	SIGNS(X)
#undef X
#define X(word) WORD_##word,
	RESERVED_WORDS(X)
#undef X
	WORD_KINDS
} word_kind;

typedef struct {
	word_kind kind;
	const char *text;              /* as it is written. A text is without its quotes, and a quote in it is there twice. */
	int line, column, length;
	int64_t number;
} word;

/* ---- types ---- */

typedef enum {
	TYPE_NUMBER,                   /* a number that has no type of its own, such as 3: universal_integer */
	TYPE_INTEGER, TYPE_LIST, TYPE_TRUTH
} type_kind;

typedef struct {
	type_kind kind;
	const char *name;
	int64_t low, high;             /* what it can count at all: its base range */
	const char *const *values;     /* the names in a list */
	int package;                   /* where it is declared, or 0 */
} ada_type;

/* A type, and so much of its range */
typedef struct {
	const ada_type *type;
	int64_t low, high;
	const char *name;
	bool known;                    /* where its range begins and ends */
} ada_subtype;

/* ---- what names stand for ---- */

typedef enum {
	IS_TYPE, IS_VARIABLE, IS_COUNTER, IS_CONSTANT, IS_NUMBER, IS_VALUE, IS_FUNCTION, IS_PROCEDURE, IS_EXCEPTION, IS_LOOP, IS_PROGRAM
} entity_kind;

struct tree;

typedef struct {
	entity_kind kind;
	const char *name;
	int line;                      /* where it is declared, or 0 if it has been there before */
	int region;                    /* the declarations that it is one of */
	int package;                   /* what it is from, or 0 */
	bool begun;                    /* its declaration isn't over yet */
	ada_subtype subtype;
	bool known;                    /* a constant, whose value is known before the program runs */
	int64_t value;                 /* or what is on the card of something that the game brings along */
	engine_kind card;              /* which card does it, for what comes from a package */
	int raised;                    /* which exception it is */
	const char *takes;             /* the name of what a procedure takes. `subtype` is what that is, and has no type if it is a text. */
	struct tree *loop;
	int slot, late;                /* on the stack, as in ada_variable */
} entity;

/* ---- the tree ---- */

typedef enum {
	/* values: beside each is what a, b and c are */
	TREE_NUMBER, TREE_TEXT, TREE_NAME,
	TREE_SELECTED,                 /* a.name */
	TREE_ATTRIBUTE,                /* a'name (b): after checking, c is the value that it is about */
	TREE_APPLY,                    /* a (b, ...) */
	TREE_QUALIFIED,                /* a'(b) */
	TREE_NAMED,                    /* name => a */
	TREE_PAREN,                    /* (a) */
	TREE_UNARY, TREE_BINARY,       /* the operator is at `at` */
	TREE_SHORT,                    /* a and then b, a or else b */
	TREE_IN,                       /* a in b | ..., and with flag: a not in */
	TREE_CHOICE,                   /* if a then b else c, as a value. c can be NULL. */
	TREE_RANGE,                    /* a .. b */
	TREE_SUBTYPE,                  /* a range b */
	TREE_OTHERS,
	/* statements */
	TREE_NULL, TREE_RETURN,
	TREE_ASSIGN,                   /* a := b */
	TREE_CALL,                     /* a */
	TREE_IF,                       /* a: its arms, b: what is after else */
	TREE_ARM,                      /* if or elsif a then b */
	TREE_CASE,                     /* case a is b */
	TREE_WHEN,                     /* when a, ... => b, and with flag: others */
	TREE_LOOP,                     /* while a loop c, for a in b loop c. With flag: in reverse */
	TREE_BLOCK,                    /* declare a begin b */
	TREE_EXIT,                     /* exit name when a */
	TREE_RAISE,                    /* raise a */
	/* declarations */
	TREE_OBJECT,                   /* a, ... : b := c. With flag: constant. Without b it is a number. */
	TREE_TYPE,                     /* type name is (a, ...), or type name is range b */
	TREE_NEW_SUBTYPE,              /* subtype name is a */
	TREE_USE,                      /* use a, ... */
	TREE_WITH,                     /* with a, ... */
	TREE_PROGRAM                   /* a: with and use, b: declarations, c: statements */
} tree_kind;

typedef struct tree {
	tree_kind kind;
	bool flag;
	int deep;                      /* so many are in one another here */
	const word *at;                /* where it is, and which operator, attribute or loop */
	const word *name;              /* that of a loop, a block, a type or the program, or NULL */
	const word *end;               /* the word where a statement or an arm of it is over */
	struct tree *a, *b, *c;
	struct tree *next;             /* the one after it in a list */
	/* These are found out by checking. */
	const ada_type *type;
	const ada_subtype *nominal;    /* the subtype of what has a name, or NULL */
	entity *is;                    /* what a name stands for */
	struct tree *to;               /* the loop that an exit leaves */
	bool known;                    /* its value is known before the program runs: a static expression */
	int64_t value, low, high;      /* that, or the numbers between which it is */
} tree;

/* ---- the translator ---- */

/* OWN is the one that the game brings along. Then WHALEY isn't there. */
enum { NO_PACKAGE, WHALEY, TEXT_IO, OWN, PACKAGES };

/* So many can be in one another: statements, brackets, and operators in a row */
enum { DEEPEST = 200 };

typedef struct {
	const char *source;
	const ada_package *own;        /* what the game brings along, or NULL */
	ada_complaint *wrong;
	bool failed;                   /* There is a complaint. The first one counts, and all goes on to the end of the program. */

	word *words;                   /* the last one is WORD_END */
	int word_count, word_room, next;
	char *copies;                  /* of the words, each with a 0 after it */
	size_t copied;

	int deep;
	tree *trees, spare;
	int tree_count, tree_room;

	entity *entities, **visible;   /* all of them, and those that can be seen, with the innermost last */
	int entity_count, visible_count;
	int given;                     /* so many of them were there before the program */
	ada_type *types;
	int type_count;
	ada_subtype *subtypes;
	int subtype_count;
	const char **values;           /* the names in all lists */
	int value_count;
	const ada_type *number, *integer, *truth;
	int region, regions;
	bool with[PACKAGES], use[PACKAGES];
	tree *loops[DEEPEST + 1];      /* the ones around, with the innermost last */
	int loop_count;
	int idle;                      /* so many times it is known around here that nobody ever gets to it */
	tree **scratch;                /* room for as many as there are trees */
	char shown[8][200];            /* what is in a complaint */
	int last_shown;
} translator;

/* Says what is wrong, if nothing has been before. The second one is about what comes after a word. False, so that it can be returned. */
#if defined __GNUC__
__attribute__((format(printf, 3, 4)))
#endif
bool ada_complain(translator *t, const word *at, const char *format, ...);
#if defined __GNUC__
__attribute__((format(printf, 3, 4)))
#endif
bool ada_complain_after(translator *t, const word *at, const char *format, ...);

/* "loop", ";", Taps or 10: how a complaint shows a word. Room for something in a complaint is good until eight more have been asked for. */
const char *ada_shown(translator *t, const word *w);
char *ada_room(translator *t);
const char *ada_word_name(word_kind kind);

/* Capitals don't matter. */
bool ada_same(const char *a, const char *b);

bool ada_scan(translator *t);
tree *ada_parse(translator *t);
void ada_check(translator *t, tree *program);
bool ada_punch(translator *t, tree *program, ada_translation *to);

#endif

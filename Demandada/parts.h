/*
 * What the files of the translator have in common, and nobody else needs (see demandada.h).
 *
 * scan.c cuts the program into words. declare.c takes what is declared: types, constants, variables, subprograms and units. say.c takes
 * statements and values, assemble.c what is between "asm" and "end", and punch.c has the cards.
 */
#ifndef DEMANDADA_PARTS_H
#define DEMANDADA_PARTS_H

#include "demandada.h"
#include "engine.h"

#include <string.h>

/* ---- words ---- */

#define RESERVED_WORDS(X) \
	X(and) X(array) X(asm) X(begin) X(case) X(const) X(constructor) X(destructor) X(div) X(do) X(downto) X(else) X(end) X(exports) X(file) \
	X(for) X(function) X(goto) X(if) X(implementation) X(in) X(inherited) X(inline) X(interface) X(label) X(library) X(mod) X(nil) X(not) \
	X(object) X(of) X(or) X(packed) X(procedure) X(program) X(record) X(repeat) X(set) X(shl) X(shr) X(string) X(then) X(to) X(type) X(unit) \
	X(until) X(uses) X(var) X(while) X(with) X(xor)

#define SIGNS(X) \
	X(SEMICOLON, ";") X(COLON, ":") X(COMMA, ",") X(POINT, ".") X(OPEN, "(") X(CLOSE, ")") X(OPEN_INDEX, "[") X(CLOSE_INDEX, "]") \
	X(BECOMES, ":=") X(TO, "..") X(EQUAL, "=") X(NOT_EQUAL, "<>") X(LESS, "<") X(LESS_EQUAL, "<=") X(GREATER, ">") X(GREATER_EQUAL, ">=") \
	X(PLUS, "+") X(MINUS, "-") X(TIMES, "*") X(OVER, "/") X(POINTS_TO, "^") X(ADDRESS, "@")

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
	const char *name;              /* in small letters. The same name is always at the same place, so these can be compared. */
	const char *text;              /* what is in quotes, */
	int length;                    /* and so long */
	int64_t number;
	demandada_place at;
} word;

/* ---- types ---- */

typedef enum {
	FORM_INTEGER, FORM_TRUTH, FORM_CHAR, FORM_LIST,        /* these four can be counted */
	FORM_STRING, FORM_ARRAY, FORM_RECORD, FORM_POINTER, FORM_ROUTINE,
	FORM_ANYTHING                                          /* a parameter that has no type */
} form;

struct object;

typedef struct type {
	form form;
	const char *name;              /* or NULL */
	int size;                      /* in bytes */
	int64_t low, high;             /* of something that can be counted */
	const struct type *host;       /* what it is a part of: for 1..9 that is Integer. Otherwise itself. */
	const struct type *index, *element;
	struct object *fields;         /* of a record, or the values of a list */
	const struct type *to;         /* what a pointer leads to, or NULL */
	struct object *parameters;     /* of a subprogram in a variable */
	const struct type *result;
} type;

/* ---- what names stand for ---- */

/* What can't be declared in Pascal, as it takes more than one kind of thing, or isn't a subprogram at all */
#define BUILT_INS(X) \
	X(abs) X(addr) X(break) X(chr) X(continue) X(cseg) X(dec) X(dispose) X(dseg) X(exit) X(halt) X(hi) X(high) X(inc) X(length) X(lo) X(low) \
	X(mem) X(meml) X(memw) X(new) X(odd) X(ofs) X(ord) X(port) X(portw) X(pred) X(ptr) X(round) X(seg) X(sizeof) X(sptr) X(sseg) X(succ) \
	X(swap) X(trunc) X(write) X(writeln)

typedef enum {
#define X(name) BUILT_IN_##name,
	BUILT_INS(X)
#undef X
	BUILT_IN_COUNT
} built_in;

typedef enum { IS_CONSTANT, IS_TYPE, IS_VARIABLE, IS_FIELD, IS_ROUTINE, IS_BUILT_IN, IS_UNIT, IS_LATER } object_kind;

typedef struct scope {
	struct object *first, **last;
} scope;

typedef struct object {
	object_kind kind;
	const char *name;
	const type *type;              /* of a function that of the result, and NULL for a procedure */
	struct object *next;           /* in the same scope */
	demandada_place at;
	int64_t number;                /* of a constant, or which one it is of what is built in */
	const char *text;              /* of a constant that is a text */
	int length;
	bool global, by_reference;     /* a variable, and where it is: in the data, or so far above or below the frame */
	bool given, constant;          /* a parameter, and one with CONST. That can also get a value, and has the address of it. */
	int offset;
	/* a subprogram */
	int which;                     /* its number in the cards */
	struct object *parameters;
	int given_size;                /* so many bytes of them are on the stack */
	bool there, in_assembler, answers_interrupts;
	struct object *copied;         /* a parameter that is a copy: where its address has been given */
	struct object *result;         /* the variable for what a function gives back */
	bool gives_string;             /* A string is too long for the stack of the machine. So whoever calls says where it should be, before anything else. */
	scope *scope;                  /* of a unit */
} object;

/* ---- values ---- */

typedef enum {
	ITEM_NONE, ITEM_NUMBER, ITEM_TEXT,
	ITEM_PLACE,                    /* something in the store: nothing has been loaded, or only its address */
	ITEM_VALUE,                    /* it is on the stack */
	ITEM_CONDITION,                /* a truth is on the stack, and some may have gone on to a label already */
	ITEM_ROUTINE
} item_kind;

typedef enum {
	AT_DATA, AT_TEXTS, AT_FRAME,
	AT_KEPT,                       /* its address is kept in the frame, and `number` is where: a parameter with VAR, or the record of a WITH */
	AT_ADDRESS                     /* its address is on the stack */
} base;

typedef struct {
	item_kind kind;
	const type *type;
	int64_t number;
	const char *text;
	int length;
	base base;                     /* where a place is, */
	int64_t offset;                /* and it is so many bytes further on */
	int64_t low, high;             /* between these a number on the stack is */
	bool literal;                  /* and it was written in the program like this */
	int when_true, when_false;     /* labels, or -1 */
	bool opposite;                 /* what is on the stack is the opposite of the condition */
	object *routine;
	demandada_place at;
} item;

/* ---- cards ---- */

typedef struct {
	engine_kind kind;
	bool truth;
	int64_t first, second;
	const char *text;
	int label;                     /* or -1 */
	demandada_place at;
} card;

typedef struct {
	const char *name;
	int line;
	int card;                      /* or -1 as long as it isn't there */
	int same;                      /* another label that this one is the same as, or -1 */
	bool used;
	int height;
	int number;                    /* of those with the same name in a subprogram */
} label;

typedef struct {
	const char *name;
	int first, last;               /* its cards */
	int first_label, last_label;
	char leaves;                   /* N, T or 0 */
	demandada_place at;
} routine;

/* ---- the translator ---- */

typedef struct {
	const char *name, *text, *at, *line;
	int number;                    /* of the line */
} source;

enum { DEEPEST = 100, MOST_FILES = 32, MOST_ROUTINES = 1000, MOST_SCOPES = 64 };

/* Where names are looked up. One for WITH also says where the record is. */
typedef struct {
	scope *scope;
	bool is_with;
	item record;
} level;

typedef struct {
	const demandada_library *library;
	demandada_complaint *wrong;
	bool failed;

	void *pieces;                  /* what has been asked for with dd_keep() */
	const char **names;            /* all names, each once */
	int name_count, name_room;
	source files[MOST_FILES];
	int file_count, file;
	word word, last;               /* the next one, and the one before */

	level levels[MOST_SCOPES];
	int level_count;
	object *units;
	object *routine;               /* the subprogram that is being read, or NULL */
	const char *unit;              /* the name of the unit that is, or NULL */
	const char *program;           /* that of the program, or NULL if it has none */

	const type *shortint, *byte, *integer, *word_type, *longint, *boolean, *character, *string, *pointer, *anything;
	scope *system;

	uint8_t data[0x10000], texts[0x10000];
	int data_size, text_size;
	int frame, deepest_frame;      /* so many bytes are below the frame now, and so many have been at most */
	bool far_calls, range_checks, overflow_checks, word_align;
	bool in_inline;                /* a "/" is between two numbers, and doesn't divide them */

	card *cards, none;
	int card_count, card_room;
	label *labels;
	int label_count, label_room;
	routine *routines;
	int routine_count;
	bool reached;                  /* somebody gets to the next card */
	int height;                    /* so many things are on the stack there */
	demandada_place at;            /* what it is for */
	struct later *laters;          /* pointers to something that is only declared further on */
	int leave, go_on;              /* where BREAK and CONTINUE go to, or -1 */
	int way_out;                   /* where EXIT goes to */
	int deep;
} translator;

/* Room that is there as long as the translation is. It is all 0. */
void *dd_keep(translator *t, size_t size);

/* Says what is wrong, if nothing has been before, and returns false. From then on nobody gets anywhere, and the program is over. */
#if defined __GNUC__
__attribute__((format(printf, 3, 4)))
#endif
bool dd_complain(translator *t, demandada_place at, const char *format, ...);

/* ---- scan.c ---- */

void dd_open(translator *t, const char *name, const char *text);
void dd_next(translator *t);
const char *dd_name(translator *t, const char *text, size_t length);
const char *dd_word_name(word_kind kind);
const char *dd_shown(const word *w, char room[64]);
bool dd_take(translator *t, word_kind kind);                       /* goes on if the next word is this one */
bool dd_expect(translator *t, word_kind kind, const char *where);  /* complains if it isn't */
int dd_digit(char c);

/* ---- declare.c ---- */

bool dd_program(translator *t, const char *name, const char *text);
object *dd_find(translator *t, const char *name, int *at_level);
object *dd_find_in(const scope *s, const char *name);
object *dd_field(const type *record, const char *name);
int dd_room_in_frame(translator *t, int size);
const type *dd_type(translator *t);

/* ---- say.c ---- */

item dd_expression(translator *t);
item dd_constant(translator *t);                                       /* one that is known before the program runs */
item dd_counted_constant(translator *t);                               /* ... and the letter itself, if that is a text with a single one */
void dd_statement(translator *t);
void dd_statements(translator *t, word_kind end);                      /* up to that word, and over it */
void dd_load(translator *t, item *i);                                  /* a value gets onto the stack */
void dd_load_address(translator *t, item *i);                          /* the address of a place does */
void dd_call_system(translator *t, const char *name);                  /* what it takes has been pushed already */
int dd_text_place(translator *t, const char *text, int length);        /* where a text is among those of the program */
bool dd_countable(const type *is);
int64_t dd_number_of(translator *t, const item *i, const type *wanted);   /* of a constant, if it can be one of this type */

/* ---- assemble.c ---- */

void dd_assemble(translator *t);
void dd_inline(translator *t);

/* ---- punch.c ---- */

card *dd_put(translator *t, engine_kind kind);
void dd_put_number(translator *t, engine_kind kind, int64_t n);
void dd_put_truth(translator *t, bool truth);
void dd_put_range(translator *t, engine_kind kind, int64_t low, int64_t high);
#if defined __GNUC__
__attribute__((format(printf, 2, 3)))
#endif
void dd_instruct(translator *t, const char *format, ...);
int dd_label(translator *t, const char *name);
void dd_go(translator *t, engine_kind kind, int label);
void dd_place_label(translator *t, int label);
int dd_both(translator *t, int a, int b);                          /* makes one label of two. Each of them can be -1. */
bool dd_write(translator *t, demandada_translation *to);

#endif

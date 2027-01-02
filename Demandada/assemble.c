/*
 * The translator: what is between "asm" and "end", and INLINE (see parts.h).
 *
 * Names become numbers here: a constant is its number, and a variable is where it is, in the data or beside the frame. What comes of an
 * instruction is a text for the processor of the machine, which looks at it first. A jump becomes two cards, a question and a branch.
 *
 * The assembler goes by what Turbo Pascal's Language Guide says in its chapter on the built-in assembler.
 */
#include "parts.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- words of the assembler ---- */

typedef enum { A_NAME, A_NUMBER, A_SIGN, A_BREAK, AN_END } part_kind;

typedef struct {
	translator *t;
	part_kind kind;
	const char *name;              /* in small letters */
	int64_t number;
	char sign;
	demandada_place at;
} part;

static bool is_word(char c) { return dd_digit(c) < 36 || c == '_'; }

/* 10, $0A, 0Ah or 1010b. The first is always a digit. */
static void read_number(part *p, const char *text, size_t n)
{
	int base = 10;
	size_t from = 0, to = n;
	const char last = (char)(text[n - 1] | 32);
	if (*text == '$') { base = 16; from = 1; }
	else if (last == 'h') { base = 16; to--; }
	else if (last == 'o') { base = 8; to--; }
	else if (last == 'b') { base = 2; to--; }
	for (p->number = 0; from < to; from++) {
		const int digit = dd_digit(text[from]);
		if (digit >= base || p->number > UINT16_MAX) { dd_complain(p->t, p->at, "This is no number with 16 bits. Hexadecimal numbers are $0A or 0Ah."); return; }
		p->number = p->number * base + digit;
	}
	p->kind = A_NUMBER;
}

/* The next word. A line ends with ";" or where the line of the program does. */
static void advance(part *p)
{
	translator *t = p->t;
	source *s = &t->files[t->file];
	p->kind = AN_END;
	if (t->failed) return;
	for (;;) {
		while (*s->at == ' ' || *s->at == '\t' || *s->at == '\r') s->at++;
		if (*s->at != '{' && !(*s->at == '(' && s->at[1] == '*')) break;
		const char *end = *s->at == '{' ? "}" : "*)", *to = strstr(s->at, end);
		if (!to) { dd_complain(t, p->at, "This comment has no end."); return; }
		for (; s->at < to; s->at++) if (*s->at == '\n') { s->line = s->at + 1; s->number++; }
		s->at += strlen(end);
	}
	p->at = (demandada_place){ t->file, s->number, (int)(s->at - s->line) + 1, 1 };
	size_t n = 0;
	if (!*s->at) { dd_complain(t, p->at, "This ASM has no END."); return; }
	if (*s->at == '\n' || *s->at == ';') {
		p->kind = A_BREAK;
		if (*s->at++ == '\n') { s->line = s->at; s->number++; }
		return;
	}
	if (*s->at == '\'') {
		if (!s->at[1] || s->at[2] != '\'') { dd_complain(t, p->at, "Between quotes is one character here."); return; }
		p->kind = A_NUMBER;
		p->number = (uint8_t)s->at[1];
		s->at += 3;
		return;
	}
	if (*s->at == '$' || *s->at == '@') n = 1;
	while (is_word(s->at[n])) n++;
	p->at.length = (int)(n ? n : 1);
	if (dd_digit(*s->at) < 10 || (*s->at == '$' && n > 1)) read_number(p, s->at, n);
	else if (n) {
		p->kind = A_NAME;
		p->name = dd_name(t, s->at, n);
	} else {
		p->kind = A_SIGN;
		p->sign = *s->at;
		n = 1;
	}
	s->at += n;
}

static bool is_name(const part *p, const char *name) { return p->kind == A_NAME && !strcmp(p->name, name); }
static bool is_sign(const part *p, char sign) { return p->kind == A_SIGN && p->sign == sign; }

static bool take_sign(part *p, char sign)
{
	if (!is_sign(p, sign)) return false;
	advance(p);
	return true;
}

/* ---- operands ---- */

enum { WITH_BX = 1, WITH_BP = 2, WITH_SI = 4, WITH_DI = 8 };

typedef struct {
	const char *whole;             /* a register by itself, */
	bool place;                    /* or something in the store, or otherwise a number */
	const char *segment;
	int registers;                 /* those that are added to the number */
	int size;                      /* in bytes, or 0 */
	int64_t number;
} operand_read;

static const char *const all_registers[] = { "ax", "bx", "cx", "dx", "si", "di", "bp", "sp", "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh", "es", "cs", "ss", "ds" };
enum { REGISTERS = sizeof all_registers / sizeof *all_registers, FIRST_HALF = 8, FIRST_SEGMENT = 16 };

static int register_named(const part *p)
{
	for (int i = 0; p->kind == A_NAME && i < REGISTERS; i++) if (!strcmp(p->name, all_registers[i])) return i;
	return -1;
}

static operand_read read_sum(part *p, bool in_brackets);

/* The name of something in the program, and the fields after it */
static operand_read named(part *p)
{
	translator *t = p->t;
	operand_read o = { 0 };
	object *is = dd_find(t, p->name, NULL);
	if (!strcmp(p->name, "@result") && t->routine && t->routine->result) is = t->routine->result;
	if (!strcmp(p->name, "@data")) { advance(p); o.number = PC_DATA; return o; }
	if (!strcmp(p->name, "@code")) { advance(p); o.number = PC_CODE; return o; }
	if (!is) { dd_complain(t, p->at, "There is no %.60s.", p->name); return o; }
	if (is->kind == IS_CONSTANT && is->text && is->length != 1) { dd_complain(t, p->at, "%.60s is a text, and the assembler can't do anything with that.", p->name); return o; }
	if (is->kind != IS_CONSTANT && is->kind != IS_VARIABLE) { dd_complain(t, p->at, "%.60s is neither a constant nor a variable.", p->name); return o; }
	advance(p);
	if (is->kind == IS_CONSTANT) { o.number = is->text ? (uint8_t)*is->text : is->number; return o; }
	const type *type = is->type;
	o.place = true;
	o.number = is->offset;
	o.registers = is->global ? 0 : WITH_BP;
	while (is_sign(p, '.') && !is->by_reference) {
		advance(p);
		const object *field = p->kind == A_NAME && type->form == FORM_RECORD ? dd_field(type, p->name) : NULL;
		if (!field) { dd_complain(t, p->at, "There is no such field here."); return o; }
		o.number += field->offset;
		type = field->type;
		advance(p);
	}
	o.size = is->by_reference ? 4 : type->form == FORM_ARRAY || type->form == FORM_RECORD || type->form == FORM_STRING ? 0 : type->size;
	return o;
}

static operand_read read_factor(part *p, bool in_brackets)
{
	translator *t = p->t;
	operand_read o = { 0 };
	const int which = register_named(p);
	if (t->failed) return o;
	if (p->kind == A_NUMBER) { o.number = p->number; advance(p); return o; }
	if (take_sign(p, '(')) {
		o = read_sum(p, in_brackets);
		if (!take_sign(p, ')')) dd_complain(t, p->at, "There is no \")\" for the \"(\".");
		return o;
	}
	if (take_sign(p, '[')) {
		o = read_sum(p, true);
		o.place = true;
		if (!take_sign(p, ']')) dd_complain(t, p->at, "There is no \"]\" for the \"[\".");
		return o;
	}
	if (take_sign(p, '-')) {
		o = read_factor(p, in_brackets);
		if (o.whole || o.place || o.registers) dd_complain(t, p->at, "Only a number can be less than nothing here.");
		o.number = -o.number;
		return o;
	}
	if (is_name(p, "not")) {
		advance(p);
		o = read_factor(p, in_brackets);
		o.number = ~o.number & UINT16_MAX;
		return o;
	}
	if (is_name(p, "offset") || is_name(p, "seg")) {
		const bool offset = is_name(p, "offset");
		advance(p);
		o = read_factor(p, in_brackets);
		if (o.registers || o.segment) dd_complain(t, p->at, "Only what is in the data of the program has a fixed place.");
		return (operand_read){ .number = offset || !o.place ? o.number : PC_DATA };
	}
	if (which >= FIRST_SEGMENT) {
		const char *segment = all_registers[which];
		advance(p);
		if (take_sign(p, ':')) { o = read_sum(p, in_brackets); o.segment = segment; o.place = true; return o; }
		o.whole = segment;
		o.size = 2;
		return o;
	}
	if (which >= 0) {
		const char *name = all_registers[which];
		const int added = !strcmp(name, "bx") ? WITH_BX : !strcmp(name, "bp") ? WITH_BP : !strcmp(name, "si") ? WITH_SI : !strcmp(name, "di") ? WITH_DI : 0;
		if (in_brackets && !added) dd_complain(t, p->at, "Between brackets can be BX or BP, SI or DI, and numbers, and not %s.", name);
		advance(p);
		if (in_brackets) o.registers = added;
		else { o.whole = name; o.size = which >= FIRST_HALF ? 1 : 2; }
		return o;
	}
	if (p->kind == A_NAME) {
		const int size = is_name(p, "byte") ? 1 : is_name(p, "word") ? 2 : is_name(p, "dword") || is_name(p, "pointer") ? 4 : 0;
		if (!size) return named(p);
		advance(p);
		if (!is_name(p, "ptr")) dd_complain(t, p->at, "After BYTE, WORD or DWORD comes PTR.");
		advance(p);
		o = read_sum(p, in_brackets);
		o.size = size;
		o.place = true;
		return o;
	}
	dd_complain(t, p->at, "There has to be something for the instruction here.");
	return o;
}

static operand_read read_product(part *p, bool in_brackets)
{
	operand_read o = read_factor(p, in_brackets);
	for (;;) {
		const char sign = is_sign(p, '*') ? '*' : is_sign(p, '/') || is_name(p, "div") ? '/' : is_name(p, "mod") ? '%' : is_name(p, "and") ? '&' : is_name(p, "shl") ? '<' : is_name(p, "shr") ? '>' : 0;
		if (!sign || p->t->failed) return o;
		const demandada_place at = p->at;
		advance(p);
		const operand_read by = read_factor(p, in_brackets);
		if (o.whole || o.place || o.registers || by.whole || by.place || by.registers) dd_complain(p->t, at, "Only numbers can be calculated here.");
		else if ((sign == '/' || sign == '%') && !by.number) dd_complain(p->t, at, "Nothing can be divided by 0.");
		else if (sign == '*') o.number *= by.number;
		else if (sign == '/') o.number /= by.number;
		else if (sign == '%') o.number %= by.number;
		else if (sign == '&') o.number &= by.number;
		else if (sign == '<') o.number = by.number > 31 || by.number < 0 ? 0 : (int64_t)((uint64_t)o.number << by.number);
		else o.number = by.number > 31 || by.number < 0 ? 0 : (int64_t)((uint64_t)o.number >> by.number);
	}
}

/* Numbers, registers and places that are added: [bx + 5], or the name of something with a place in brackets after it */
static operand_read read_sum(part *p, bool in_brackets)
{
	operand_read o = read_product(p, in_brackets);
	for (;;) {
		const bool less = is_sign(p, '-'), more = is_sign(p, '+');
		if (p->t->failed || !(less || more || is_sign(p, '['))) return o;
		const demandada_place at = p->at;
		if (less || more) advance(p);
		const operand_read by = read_product(p, in_brackets);
		if (o.whole || by.whole || (less && (by.place || by.registers)) || o.registers & by.registers) { dd_complain(p->t, at, "These two can't be added."); return o; }
		o.number += less ? -by.number : by.number;
		o.registers |= by.registers;
		o.place = o.place || by.place;
		if (!o.size) o.size = by.size;
		if (!o.segment) o.segment = by.segment;
	}
}

/* ---- instructions ---- */

typedef struct {
	enum { INSTRUCTION, LABEL, JUMP, CALL } what;
	const char *text;              /* an instruction, or what a jump asks. NULL if it always goes. */
	const char *name;              /* of a place */
	const object *called;
	demandada_place at;
} line;

typedef struct { line *lines; int count, room; } block;

static line *add_line(block *b, int what, demandada_place at)
{
	if (b->count == b->room) {
		b->room = b->room * 2 + 64;
		b->lines = realloc(b->lines, sizeof *b->lines * (size_t)b->room);
		if (!b->lines) { fputs("There isn't enough memory for this program.\n", stderr); exit(2); }
	}
	b->lines[b->count] = (line){ .what = what, .at = at };
	return &b->lines[b->count++];
}

/* What a jump asks. Some have more than one name. */
static const struct { const char *name, *question; } jumps[] = {
	{ "jo", "o" }, { "jno", "no" }, { "jc", "c" }, { "jb", "c" }, { "jnae", "c" }, { "jnc", "nc" }, { "jae", "nc" }, { "jnb", "nc" }, { "jz", "z" }, { "je", "z" },
	{ "jnz", "nz" }, { "jne", "nz" }, { "jbe", "be" }, { "jna", "be" }, { "ja", "a" }, { "jnbe", "a" }, { "js", "s" }, { "jns", "ns" }, { "jl", "l" }, { "jnge", "l" },
	{ "jge", "ge" }, { "jnl", "ge" }, { "jle", "le" }, { "jng", "le" }, { "jg", "g" }, { "jnle", "g" }, { "jcxz", "cxz" },
	{ "loop", "loop" }, { "loope", "loopz" }, { "loopz", "loopz" }, { "loopne", "loopnz" }, { "loopnz", "loopnz" }, { "jmp", NULL },
};

/* One operand, as the processor wants to have it. `says_size` if nothing else says how large it is. */
static int write_operand(char *to, size_t size, const operand_read *o, bool says_size)
{
	static const char *const sizes[] = { "", "byte ptr ", "word ptr ", "", "dword ptr " };
	char number[32] = "";
	if (o->whole) return snprintf(to, size, "%s", o->whole);
	if (!o->place) return snprintf(to, size, "%" PRId64, o->number);
	if (o->number || !o->registers) snprintf(number, sizeof number, o->registers ? "%+" PRId64 : "%" PRId64, o->number);
	const char *base = o->registers & WITH_BX ? "bx" : o->registers & WITH_BP ? "bp" : "", *index = o->registers & WITH_SI ? "si" : o->registers & WITH_DI ? "di" : "";
	return snprintf(to, size, "%s%s%s[%s%s%s%s]", says_size ? sizes[o->size] : "", o->segment ? o->segment : "", o->segment ? ":" : "", base, *base && *index ? "+" : "", index, number);
}

/* What is known about the sizes of both has to be the same. */
static bool same_sizes(translator *t, const operand_read *o, int count, demandada_place at, const char *name)
{
	if (count < 2 || !o[0].size || !o[1].size || o[0].size == o[1].size) return true;
	if (!strncmp(name, "sh", 2) || !strncmp(name, "sa", 2) || !strncmp(name, "ro", 2) || !strncmp(name, "rc", 2) || !strcmp(name, "in") || !strcmp(name, "out")) return true;
	if (!strcmp(name, "lds") || !strcmp(name, "les") || !strcmp(name, "lea")) return true;
	return dd_complain(t, at, "These two are not of the same size: one has %d bytes, and the other %d.", o[0].size, o[1].size);
}

/* An instruction, from its name to the end of the line */
static void read_instruction(part *p, block *b)
{
	translator *t = p->t;
	static const char *const prefixes[] = { "rep", "repe", "repz", "repne", "repnz" };
	const demandada_place at = p->at;
	const char *prefix = NULL, *name = p->name;
	for (size_t i = 0; i < sizeof prefixes / sizeof *prefixes; i++) if (is_name(p, prefixes[i])) prefix = prefixes[i];
	advance(p);
	if (prefix) {
		while (p->kind == A_BREAK) advance(p);                         /* It can be in a line of its own. */
		if (p->kind != A_NAME) { dd_complain(t, p->at, "After REP comes what is to be repeated."); return; }
		name = p->name;
		advance(p);
	}
	for (size_t i = 0; i < sizeof jumps / sizeof *jumps; i++) {
		if (strcmp(name, jumps[i].name)) continue;
		if (is_name(p, "short") || is_name(p, "near")) advance(p);
		if (p->kind != A_NAME || *p->name != '@') { dd_complain(t, p->at, "A jump goes to a place in this ASM, and its name begins with \"@\"."); return; }
		line *l = add_line(b, JUMP, at);
		l->text = jumps[i].question;
		l->name = p->name;
		advance(p);
		return;
	}
	if (!strcmp(name, "call")) {
		const object *o = p->kind == A_NAME ? dd_find(t, p->name, NULL) : NULL;
		if (!o || o->kind != IS_ROUTINE) { dd_complain(t, p->at, "CALL needs the name of a subprogram."); return; }
		add_line(b, CALL, at)->called = o;
		advance(p);
		return;
	}
	if (!strcmp(name, "ret") || !strcmp(name, "retf") || !strcmp(name, "retn") || !strcmp(name, "iret")) { dd_complain(t, at, "A subprogram goes back at its END, and not by itself."); return; }

	operand_read operands[3];
	int count = 0;
	if (p->kind != A_BREAK && !is_name(p, "end")) {
		do {
			if (count == 3) { dd_complain(t, p->at, "No instruction has more than three operands."); return; }
			operands[count++] = read_sum(p, false);
		} while (!t->failed && take_sign(p, ','));
	}
	if (t->failed || !same_sizes(t, operands, count, at, name)) return;
	char text[200], wrong[200];
	int n = snprintf(text, sizeof text, "%s%s%s", prefix ? prefix : "", prefix ? " " : "", name);
	const bool says_size = count == 1 || (count > 1 && !operands[0].whole && !operands[1].whole);
	for (int i = 0; i < count; i++) {
		n += snprintf(text + n, sizeof text - (size_t)n, i ? ", " : " ");
		n += write_operand(text + n, sizeof text - (size_t)n, &operands[i], says_size);
	}
	instruction is;
	if (!processor_read(text, &is, wrong, sizeof wrong)) { dd_complain(t, at, "%s", wrong); return; }
	char *kept = dd_keep(t, (size_t)n + 1);
	memcpy(kept, text, (size_t)n);
	add_line(b, INSTRUCTION, at)->text = kept;
}

/* ---- the block ---- */

/* Whether a line after this one jumps to this place */
static bool comes_later(const block *b, int from, const char *name)
{
	for (int i = from; i < b->count; i++) if (b->lines[i].what == JUMP && b->lines[i].name == name) return true;
	return false;
}

static int find_label(const block *b, const char *name)
{
	for (int i = 0; i < b->count; i++) if (b->lines[i].what == LABEL && b->lines[i].name == name) return i;
	return -1;
}

/* The machine looks through the cards from top to bottom, and wants to have been at a place before somebody goes back to it. So whoever
 * is only gone back to gets a branch at the beginning that is never taken. */
static void help_backwards(translator *t, const block *b, const int *labels)
{
	bool *jumped = calloc((size_t)b->count + 1, sizeof *jumped), reached = true;
	for (int i = 0; jumped && i < b->count; i++) {
		const line *l = &b->lines[i];
		if (l->what == LABEL) {
			if (!reached && !jumped[i] && comes_later(b, i, l->name)) {
				dd_put_truth(t, false);
				dd_go(t, CARD_BRANCH_IF_TRUE, labels[i]);
				reached = true;
			}
			reached = reached || jumped[i];
		} else if (l->what == JUMP && reached) {
			jumped[find_label(b, l->name)] = true;
			reached = l->text != NULL;
		}
	}
	free(jumped);
}

static void punch_block(translator *t, const block *b)
{
	int *labels = calloc((size_t)b->count + 1, sizeof *labels);
	for (int i = 0; labels && i < b->count; i++) {
		const line *l = &b->lines[i];
		if (l->what == JUMP && find_label(b, l->name) < 0) { dd_complain(t, l->at, "There is no %.60s in this ASM.", l->name); break; }
		if (l->what != LABEL) continue;
		if (find_label(b, l->name) != i) { dd_complain(t, l->at, "There is a %.60s already.", l->name); break; }
		labels[i] = dd_label(t, l->name + 1);
		t->labels[labels[i]].line = 0;
	}
	if (labels && !t->failed) {
		help_backwards(t, b, labels);
		for (int i = 0; i < b->count; i++) {
			const line *l = &b->lines[i];
			t->at = l->at;
			if (l->what == LABEL) dd_place_label(t, labels[i]);
			else if (l->what == INSTRUCTION) dd_put(t, CARD_INSTRUCT)->text = l->text;
			else if (l->what == JUMP) {
				if (l->text) dd_put(t, CARD_CONDITION)->text = l->text;
				dd_go(t, l->text ? CARD_BRANCH_IF_TRUE : CARD_BRANCH, labels[find_label(b, l->name)]);
			} else {
				dd_put_number(t, CARD_CALL, l->called->which);
				if (!l->called->type || l->called->gives_string) continue;
				if (t->reached) t->height++;
				if (l->called->type->form == FORM_TRUTH) dd_put(t, CARD_TRUTH_NUMBER);
				dd_put_number(t, CARD_STORE_REGISTER, PC_AX);
			}
		}
	}
	free(labels);
}

void dd_assemble(translator *t)
{
	source *s = &t->files[t->file];
	block b = { 0 };
	part p = { .t = t };
	if (t->failed) return;
	s->at = s->line + t->word.at.column - 1;                               /* back to before the first word, which was read as one of Pascal */
	for (advance(&p); !t->failed && !is_name(&p, "end"); ) {
		if (p.kind == A_BREAK) { advance(&p); continue; }
		if (p.kind != A_NAME) { dd_complain(t, p.at, "There has to be an instruction here, or a place such as @here:"); break; }
		if (*p.name == '@') {
			add_line(&b, LABEL, p.at)->name = p.name;
			advance(&p);
			if (!take_sign(&p, ':')) dd_complain(t, p.at, "After the name of a place comes \":\".");
			continue;
		}
		read_instruction(&p, &b);
		if (!t->failed && p.kind != A_BREAK && !is_name(&p, "end")) dd_complain(t, p.at, "There is more in this line than an instruction.");
	}
	if (!t->failed) punch_block(t, &b);
	free(b.lines);
	t->word = (word){ .kind = WORD_end, .at = p.at };
	dd_next(t);
}

/* ---- INLINE ---- */

/* INLINE ($9C): the numbers are instructions as the processor reads them. These are the ones that are known here. */
static const char *instruction_of(const uint8_t *bytes, int count, int *used, char room[32])
{
	static const struct { uint8_t bytes[3]; int count; const char *text; } known[] = {
		{ { 0x0F, 0x20, 0xC2 }, 3, "mov edx, cr0" }, { { 0x9C }, 1, "pushf" }, { { 0x9D }, 1, "popf" }, { { 0xFA }, 1, "cli" }, { { 0xFB }, 1, "sti" }, { { 0xFC }, 1, "cld" },
		{ { 0xFD }, 1, "std" }, { { 0xF8 }, 1, "clc" }, { { 0xF9 }, 1, "stc" }, { { 0x90 }, 1, "nop" }, { { 0x60 }, 1, "pusha" }, { { 0x61 }, 1, "popa" },
	};
	for (size_t i = 0; i < sizeof known / sizeof *known; i++)
		if (known[i].count <= count && !memcmp(bytes, known[i].bytes, (size_t)known[i].count)) { *used = known[i].count; return known[i].text; }
	*used = 2;
	if (count < 2 || *bytes != 0xCD) return NULL;
	snprintf(room, 32, "int %d", bytes[1]);
	return room;
}

void dd_inline(translator *t)
{
	uint8_t bytes[256];
	char room[32];
	int count = 0, used = 0;
	const demandada_place at = t->last.at;
	dd_expect(t, SIGN_OPEN, " before the numbers");
	t->in_inline = true;
	do {
		const item n = dd_constant(t);
		if (t->failed) return;
		if (n.kind != ITEM_NUMBER || n.number < 0 || n.number > UINT16_MAX || count + 2 > (int)sizeof bytes) { dd_complain(t, n.at, "There have to be numbers here, from 0 to 65535."); return; }
		bytes[count++] = (uint8_t)n.number;
		if (n.number > 255) bytes[count++] = (uint8_t)(n.number >> 8);
	} while (dd_take(t, SIGN_OVER));
	t->in_inline = false;
	dd_expect(t, SIGN_CLOSE, " after the numbers");
	for (int i = 0; i < count; i += used) {
		const char *text = instruction_of(bytes + i, count - i, &used, room);
		if (!text) { dd_complain(t, at, "The instruction with the number $%02X is not known here. ASM can say what it is.", bytes[i]); return; }
		dd_instruct(t, "%s", text);
	}
}

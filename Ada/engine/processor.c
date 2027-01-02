/*
 * The processor at work (see processor.h).
 */
#include "processor.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What can be beside the name of an operation */
typedef enum {
	NOTHING,
	TWO,                           /* something, and something else of the same size that isn't changed */
	COMPARED,                      /* the same, and nothing is changed */
	SWAPPED,
	ONE,
	SHIFTED,                       /* something, and by how much: a number, or CL */
	PRODUCT,                       /* IMUL can have one of them, or a register, something else, and a number */
	ONTO,                          /* what goes onto the stack: 16 bits, and a number, too */
	OFF,                           /* what comes off it */
	ADDRESSED,                     /* a register, and something in the store */
	STRING,                        /* no operand, and a size in its name. It can be repeated. */
	FROM_PORT, TO_PORT,
	A_NUMBER
} form;

/* name, form, and for a string the size */
#define OPERATIONS(X) \
	X(MOV, TWO, 0) X(ADD, TWO, 0) X(ADC, TWO, 0) X(SUB, TWO, 0) X(SBB, TWO, 0) X(AND, TWO, 0) X(OR, TWO, 0) X(XOR, TWO, 0) \
	X(CMP, COMPARED, 0) X(TEST, COMPARED, 0) X(XCHG, SWAPPED, 0) \
	X(INC, ONE, 0) X(DEC, ONE, 0) X(NOT, ONE, 0) X(NEG, ONE, 0) X(MUL, ONE, 0) X(DIV, ONE, 0) X(IDIV, ONE, 0) X(IMUL, PRODUCT, 0) \
	X(SHL, SHIFTED, 0) X(SAL, SHIFTED, 0) X(SHR, SHIFTED, 0) X(SAR, SHIFTED, 0) \
	X(ROL, SHIFTED, 0) X(ROR, SHIFTED, 0) X(RCL, SHIFTED, 0) X(RCR, SHIFTED, 0) \
	X(PUSH, ONTO, 0) X(POP, OFF, 0) X(LEA, ADDRESSED, 0) X(LDS, ADDRESSED, 0) X(LES, ADDRESSED, 0) \
	X(MOVSB, STRING, 1) X(MOVSW, STRING, 2) X(STOSB, STRING, 1) X(STOSW, STRING, 2) X(LODSB, STRING, 1) X(LODSW, STRING, 2) \
	X(CMPSB, STRING, 1) X(CMPSW, STRING, 2) X(SCASB, STRING, 1) X(SCASW, STRING, 2) \
	X(INSB, STRING, 1) X(INSW, STRING, 2) X(OUTSB, STRING, 1) X(OUTSW, STRING, 2) \
	X(IN, FROM_PORT, 0) X(OUT, TO_PORT, 0) X(INT, A_NUMBER, 0) \
	X(PUSHA, NOTHING, 0) X(POPA, NOTHING, 0) X(PUSHF, NOTHING, 0) X(POPF, NOTHING, 0) X(CBW, NOTHING, 0) X(CWD, NOTHING, 0) \
	X(CLC, NOTHING, 0) X(STC, NOTHING, 0) X(CMC, NOTHING, 0) X(CLD, NOTHING, 0) X(STD, NOTHING, 0) X(CLI, NOTHING, 0) X(STI, NOTHING, 0) \
	X(XLAT, NOTHING, 0) X(NOP, NOTHING, 0) X(IRET, NOTHING, 0) X(CR0, NOTHING, 0)

typedef enum {
#define X(name, form, size) OP_##name,
	OPERATIONS(X)
#undef X
	OPERATION_COUNT
} operation;

static const struct { const char *name; form form; uint8_t size; } operations[] = {
#define X(name, form, size) { #name, form, size },
	OPERATIONS(X)
#undef X
};

/* ---- reading ---- */

typedef struct {
	const char *at;
	char word[32];                 /* the next one, in small letters, or one sign */
	char *wrong;
	size_t size;
} reading;

static bool complain(reading *r, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(r->wrong, r->size, format, args);
	va_end(args);
	return false;
}

static void next(reading *r)
{
	size_t n = 0;
	r->at += strspn(r->at, " \t");
	if (isalnum((unsigned char)*r->at))
		while (isalnum((unsigned char)r->at[n])) n++;
	else n = *r->at != 0;
	const size_t kept = n < sizeof r->word ? n : sizeof r->word - 1;
	for (size_t i = 0; i < kept; i++) r->word[i] = (char)tolower((unsigned char)r->at[i]);
	r->word[kept] = 0;
	r->at += n;
}

static bool is(const reading *r, const char *word) { return !strcmp(r->word, word); }

static bool take(reading *r, const char *word)
{
	if (!is(r, word)) return false;
	next(r);
	return true;
}

static int found(const char *word, const char *const *names, int count)
{
	for (int i = 0; i < count; i++) if (!strcmp(word, names[i])) return i;
	return -1;
}

static const char *const whole[] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" };
static const char *const half[] = { "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh" };
static const char *const segment[] = { "es", "cs", "ss", "ds" };

static bool number(reading *r, int32_t *n)
{
	const bool less = take(r, "-");
	if (!isdigit((unsigned char)*r->word)) return complain(r, "\"%s\" is no number.", r->word);
	const long value = strtol(r->word, NULL, 10);
	if (value > 65535) return complain(r, "%s is too large. There is room for 16 bits.", r->word);
	*n = (int32_t)(less ? -value : value);
	next(r);
	return true;
}

/* [bx+si-5] */
static bool in_store(reading *r, operand *o)
{
	o->kind = ON_STORE;
	o->base = o->index = -1;
	do {
		const bool less = take(r, "-");
		if (!less) take(r, "+");
		const int which = found(r->word, whole, 8);
		int32_t n;
		if ((which == PC_BX || which == PC_BP) && !less && o->base < 0) { o->base = (int8_t)which; next(r); }
		else if ((which == PC_SI || which == PC_DI) && !less && o->index < 0) { o->index = (int8_t)which; next(r); }
		else if (which >= 0) return complain(r, "%s can't be in these brackets. There can be BX or BP, SI or DI, and numbers.", r->word);
		else if (number(r, &n)) o->number += less ? -n : n;
		else return false;
	} while (is(r, "+") || is(r, "-"));
	return take(r, "]") || complain(r, "There is no \"]\" for the \"[\".");
}

/* One operand. Its size is in bytes, or 0 if nobody can tell. */
static bool read_operand(reading *r, operand *o, int *size)
{
	static const char *const sizes[] = { "", "byte", "word", "", "dword" };
	int which;
	*o = (operand){ .kind = ON_NOTHING };
	*size = 0;
	if ((which = found(r->word, sizes + 1, 4)) >= 0) {
		*size = which + 1;
		next(r);
		if (!take(r, "ptr")) return complain(r, "After BYTE, WORD or DWORD comes PTR.");
	}
	if ((which = found(r->word, whole, 8)) >= 0) *o = (operand){ .kind = ON_REGISTER, .which = (uint8_t)which }, *size = 2;
	else if ((which = found(r->word, half, 8)) >= 0) *o = (operand){ .kind = ON_HALF, .which = (uint8_t)which }, *size = 1;
	else if ((which = found(r->word, segment, 4)) >= 0) {
		next(r);
		if (!take(r, ":")) { *o = (operand){ .kind = ON_SEGMENT, .which = (uint8_t)which }; *size = 2; return true; }
		if (!take(r, "[")) return complain(r, "After %s: comes something in brackets.", segment[which]);
		if (!in_store(r, o)) return false;
		o->segment = (uint8_t)which;
		return true;
	} else if (take(r, "[")) {
		if (!in_store(r, o)) return false;
		o->segment = o->base == PC_BP ? PC_SS : PC_DS;
		return true;
	} else if (*size) return complain(r, "After PTR comes something in brackets.");
	else {
		o->kind = ON_NUMBER;
		return number(r, &o->number);
	}
	next(r);
	return true;
}

static bool fits(reading *r, instruction *is, int count, const int *sizes, int third)
{
	const char *name = operations[is->operation].name;
	const form form = operations[is->operation].form;
	const operand *to = &is->to, *from = &is->from;
	const bool segments = to->kind == ON_SEGMENT || from->kind == ON_SEGMENT;
	const int wanted = form == NOTHING || form == STRING ? 0 : form == ONE || form == ONTO || form == OFF || form == A_NUMBER ? 1 : 2;
	if (count != wanted && form != PRODUCT) return complain(r, "%s has %d operand%s, and not %d.", name, wanted, wanted == 1 ? "" : "s", count);
	if (is->repeats && form != STRING) return complain(r, "%s can't be repeated.", name);
	switch (form) {
	case NOTHING: return true;
	case STRING: is->size = operations[is->operation].size; return true;
	case A_NUMBER: return to->kind == ON_NUMBER || complain(r, "%s has a number.", name);
	case FROM_PORT: case TO_PORT: {
		const operand *port = form == FROM_PORT ? from : to, *value = form == FROM_PORT ? to : from;
		const int size = sizes[form == TO_PORT];
		if (!(value->kind == ON_HALF || value->kind == ON_REGISTER) || value->which != 0 || (port->kind != ON_NUMBER && !(port->kind == ON_REGISTER && port->which == PC_DX)))
			return complain(r, "%s is between AL or AX and a port, which is a number, or DX.", name);
		is->size = (uint8_t)size;
		return true;
	}
	case ADDRESSED:
		is->size = is->operation == OP_LEA ? 2 : 4;
		if (to->kind != ON_REGISTER || from->kind != ON_STORE || (sizes[1] && sizes[1] != is->size))
			return complain(r, "%s has a register with 16 bits, and something in brackets.", name);
		return true;
	case SHIFTED:
		if (to->kind == ON_NUMBER || to->kind == ON_SEGMENT || (from->kind != ON_NUMBER && !(from->kind == ON_HALF && from->which == PC_CX)))
			return complain(r, "%s is by a number, or by CL.", name);
		is->size = (uint8_t)sizes[0];
		break;
	case PRODUCT:
		if (count == 1) { is->size = (uint8_t)sizes[0]; break; }
		if (count == 2 && from->kind == ON_NUMBER) {
			is->to.number = from->number;
			is->from = *to;
		} else if (count == 3) is->to.number = third;
		else return complain(r, "%s has one operand, or a register, and a number at the end.", name);
		if (to->kind != ON_REGISTER || sizes[count - 2] != 2) return complain(r, "%s puts this into a register with 16 bits.", name);
		is->size = 2;
		is->repeats = 1;                                      /* this is the one with a number */
		return true;
	case ONTO: case OFF:
		is->size = 2;
		if (sizes[0] > 2 || sizes[0] == 1 || (form == OFF && (to->kind == ON_NUMBER || (to->kind == ON_SEGMENT && to->which == PC_CS))))
			return complain(r, "%s is for 16 bits.", name);
		return true;
	default: is->size = (uint8_t)(sizes[0] ? sizes[0] : sizes[1]);
	}
	if (to->kind == ON_NUMBER) return complain(r, "%s would change a number.", name);
	if (!is->size) return complain(r, "Nobody can tell whether this is a byte or a word. BYTE PTR or WORD PTR says so.");
	if (is->size > 2) return complain(r, "%s is for 8 or 16 bits.", name);
	if (form != TWO && form != COMPARED && form != SWAPPED) return !segments || complain(r, "%s is not for a segment.", name);
	if (from->kind != ON_NUMBER && sizes[1] && sizes[1] != is->size) return complain(r, "One of these has 8 bits, and the other 16.");
	if (from->kind == ON_NUMBER && (form == SWAPPED || (is->size == 1 && (from->number > 255 || from->number < -128))))
		return complain(r, form == SWAPPED ? "%s would change a number." : "%s has only room for 8 bits here.", name);
	if (to->kind == ON_STORE && from->kind == ON_STORE) return complain(r, "Only one of the two can be in the store.");
	if (segments && (is->operation != OP_MOV || (to->kind == ON_SEGMENT && (to->which == PC_CS || from->kind == ON_NUMBER || from->kind == ON_SEGMENT))))
		return complain(r, "A segment gets what is in a register or in the store, and only by MOV, or from the stack.");
	return true;
}

bool processor_read(const char *text, instruction *to, char *wrong, size_t size)
{
	reading r = { .at = text, .wrong = wrong, .size = size };
	int sizes[3] = { 0 }, count = 0;
	operand more = { 0 };
	*to = (instruction){ .operation = OPERATION_COUNT };
	next(&r);
	if (take(&r, "rep") || take(&r, "repe") || take(&r, "repz")) to->repeats = 1;
	else if (take(&r, "repne") || take(&r, "repnz")) to->repeats = 2;
	if (!strcmp(text, "mov edx, cr0")) { to->operation = OP_CR0; return true; }
	for (int i = 0; i < OPERATION_COUNT; i++) {
		size_t n = 0;
		while (r.word[n] && operations[i].name[n] == toupper((unsigned char)r.word[n])) n++;
		if (!r.word[n] && !operations[i].name[n]) to->operation = (uint8_t)i;
	}
	if (to->operation == OPERATION_COUNT) return complain(&r, *r.word ? "%s is not an instruction that is known here." : "There is no instruction here.", r.word);
	next(&r);
	if (*r.word) {
		do {
			if (count == 3) return complain(&r, "There are too many operands.");
			if (!read_operand(&r, count == 0 ? &to->to : count == 1 ? &to->from : &more, &sizes[count])) return false;
			count++;
		} while (take(&r, ","));
	}
	if (*r.word) return complain(&r, "There is more in this line than an instruction: %s", r.word);
	if (count == 3 && more.kind != ON_NUMBER) return complain(&r, "The third operand is a number.");
	return fits(&r, to, count, sizes, more.number);
}

/* In pairs, and the second is the opposite of the first */
static const char *const questions[] = { "o", "no", "c", "nc", "z", "nz", "be", "a", "s", "ns", "l", "ge", "le", "g", "cxz", "loop", "loopz", "loopnz" };

int processor_question(const char *text) { return found(text, questions, sizeof questions / sizeof *questions); }

/* ---- doing ---- */

static uint32_t mask(int size) { return size == 1 ? 0xFF : 0xFFFF; }
static uint32_t top(int size) { return size == 1 ? 0x80 : 0x8000; }

static uint32_t address_of(const pc *p, const operand *o)
{
	uint32_t offset = (uint32_t)o->number;
	if (o->base >= 0) offset += p->registers[o->base];
	if (o->index >= 0) offset += p->registers[o->index];
	return pc_address(p->segments[o->segment], offset);
}

static uint32_t get(const pc *p, const operand *o, int size)
{
	switch (o->kind) {
	case ON_REGISTER: return p->registers[o->which];
	case ON_HALF: return p->registers[o->which & 3] >> (o->which & 4) * 2 & 0xFF;
	case ON_SEGMENT: return p->segments[o->which];
	case ON_NUMBER: return (uint32_t)o->number & mask(size);
	case ON_STORE: return pc_load(p, address_of(p, o), size);
	default: return 0;
	}
}

static void set_half(pc *p, int which, uint32_t n)
{
	uint16_t *r = &p->registers[which & 3];
	*r = (uint16_t)(which & 4 ? (*r & 0xFF) | (n & 0xFF) << 8 : (*r & 0xFF00) | (n & 0xFF));
}

static void put(pc *p, const operand *o, int size, uint32_t n)
{
	switch (o->kind) {
	case ON_REGISTER: p->registers[o->which] = (uint16_t)n; break;
	case ON_HALF: set_half(p, o->which, n); break;
	case ON_SEGMENT: p->segments[o->which] = (uint16_t)n; break;
	case ON_STORE: pc_store(p, address_of(p, o), size, n); break;
	default: break;
	}
}

/* What a number says about itself */
static uint32_t told(pc *p, uint32_t n, int size)
{
	n &= mask(size);
	p->zero = n == 0;
	p->sign = n & top(size);
	return n;
}

static uint32_t sum(pc *p, uint32_t x, uint32_t y, uint32_t more, int size)
{
	const uint32_t n = x + y + more;
	p->carry = n > mask(size);
	p->overflow = (x ^ n) & (y ^ n) & top(size);
	return told(p, n, size);
}

static uint32_t difference(pc *p, uint32_t x, uint32_t y, uint32_t more, int size)
{
	const uint32_t n = x - y - more;
	p->carry = x < y + more;
	p->overflow = (x ^ y) & (x ^ n) & top(size);
	return told(p, n, size);
}

static uint32_t bits(pc *p, uint32_t n, int size)
{
	p->carry = p->overflow = false;
	return told(p, n, size);
}

/* One bit after the other. The 80286 looks at five bits of the number, and if it is 0, nothing changes, not even a flag. */
static uint32_t shifted(pc *p, int operation, uint32_t n, uint32_t by, int size)
{
	const uint32_t first = n;
	by &= 31;
	if (!by) return n;
	for (uint32_t i = 0; i < by; i++) {
		const bool high = n & top(size), low = n & 1, carry = p->carry;
		switch (operation) {
		case OP_SHL: case OP_SAL: p->carry = high; n = n << 1; break;
		case OP_SHR: p->carry = low; n = n >> 1; break;
		case OP_SAR: p->carry = low; n = n >> 1 | (high ? top(size) : 0); break;
		case OP_ROL: p->carry = high; n = n << 1 | high; break;
		case OP_ROR: p->carry = low; n = n >> 1 | (low ? top(size) : 0); break;
		case OP_RCL: p->carry = high; n = n << 1 | carry; break;
		default: p->carry = low; n = n >> 1 | (carry ? top(size) : 0); break;
		}
		n &= mask(size);
	}
	/* Whether the sign has changed is only known for one bit. For more of them this is what processors do. */
	const bool high = n & top(size), second = n & top(size) >> 1;
	if (operation == OP_SHL || operation == OP_SAL || operation == OP_ROL || operation == OP_RCL) p->overflow = high != p->carry;
	else p->overflow = operation == OP_SAR ? false : operation == OP_SHR ? by == 1 && (first & top(size)) : high != second;
	if (operation == OP_SHL || operation == OP_SAL || operation == OP_SHR || operation == OP_SAR) told(p, n, size);
	return n;
}

static int32_t with_sign(uint32_t n, int size) { return size == 1 ? (int8_t)n : (int16_t)n; }

/* The result is twice as long: AX, or DX and AX. */
static void multiply(pc *p, uint32_t x, bool signs, int size)
{
	const uint32_t a = p->registers[PC_AX] & mask(size);
	const uint32_t n = signs ? (uint32_t)(with_sign(a, size) * with_sign(x, size)) : a * x;
	p->registers[PC_AX] = (uint16_t)n;
	if (size == 2) p->registers[PC_DX] = (uint16_t)(n >> 16);
	p->carry = p->overflow = signs ? (int32_t)n != with_sign(n, size) : n >> 8 * size != 0;
}

/* Whoever divides by nothing, or gets more than there is room for, has an error that DOS ends the program for. Turbo Pascal calls it 200. */
static void divide(pc *p, uint32_t by, bool signs, int size)
{
	const uint32_t n = size == 1 ? p->registers[PC_AX] : (uint32_t)p->registers[PC_DX] << 16 | p->registers[PC_AX];
	int64_t from = n, divisor = by, most = mask(size), least = 0;
	if (signs) {
		from = size == 1 ? (int16_t)n : (int32_t)n;
		divisor = with_sign(by, size);
		most = mask(size) >> 1;
		least = -most - 1;
	}
	if (!divisor || from / divisor > most || from / divisor < least) {
		p->over = true;
		p->code = 200;
		return;
	}
	const uint32_t times = (uint32_t)(from / divisor), rest = (uint32_t)(from % divisor);
	if (size == 1) p->registers[PC_AX] = (uint16_t)((rest & 0xFF) << 8 | (times & 0xFF));
	else {
		p->registers[PC_AX] = (uint16_t)times;
		p->registers[PC_DX] = (uint16_t)rest;
	}
}

/* ---- strings ---- */

static uint32_t here(const pc *p) { return pc_address(p->segments[PC_DS], p->registers[PC_SI]); }
static uint32_t there(const pc *p) { return pc_address(p->segments[PC_ES], p->registers[PC_DI]); }

static void move_on(pc *p, int which, int size) { p->registers[which] = (uint16_t)(p->registers[which] + (p->backwards ? -size : size)); }

static void string_once(pc *p, int operation, int size)
{
	uint32_t a = p->registers[PC_AX] & mask(size);
	switch (operation) {
	case OP_MOVSB: case OP_MOVSW: pc_store(p, there(p), size, pc_load(p, here(p), size)); move_on(p, PC_SI, size); move_on(p, PC_DI, size); break;
	case OP_STOSB: case OP_STOSW: pc_store(p, there(p), size, a); move_on(p, PC_DI, size); break;
	case OP_LODSB: case OP_LODSW:
		a = pc_load(p, here(p), size);
		if (size == 1) set_half(p, 0, a);
		else p->registers[PC_AX] = (uint16_t)a;
		move_on(p, PC_SI, size);
		break;
	case OP_CMPSB: case OP_CMPSW:
		difference(p, pc_load(p, here(p), size), pc_load(p, there(p), size), 0, size);
		move_on(p, PC_SI, size);
		move_on(p, PC_DI, size);
		break;
	case OP_SCASB: case OP_SCASW: difference(p, a, pc_load(p, there(p), size), 0, size); move_on(p, PC_DI, size); break;
	case OP_INSB: case OP_INSW:
		for (int i = 0; i < size; i++)
			pc_store(p, pc_address(p->segments[PC_ES], p->registers[PC_DI] + (unsigned)i), 1, pc_in(p, (uint16_t)(p->registers[PC_DX] + i)));
		move_on(p, PC_DI, size);
		break;
	default:
		for (int i = 0; i < size; i++)
			pc_out(p, (uint16_t)(p->registers[PC_DX] + i), (uint8_t)pc_load(p, pc_address(p->segments[PC_DS], p->registers[PC_SI] + (unsigned)i), 1));
		move_on(p, PC_SI, size);
	}
}

/* All at once, if that is the same: forward, and without getting to the end of a segment */
static bool string_at_once(pc *p, int operation, int size)
{
	const uint32_t count = (uint32_t)p->registers[PC_CX] * (uint32_t)size;
	if (p->backwards || p->registers[PC_DI] + count > 0x10000) return false;
	if (operation == OP_MOVSB || operation == OP_MOVSW) {
		if (p->registers[PC_SI] + count > 0x10000) return false;
		pc_copy(p, there(p), here(p), count);
		p->registers[PC_SI] = (uint16_t)(p->registers[PC_SI] + count);
	} else if (operation == OP_STOSB || operation == OP_STOSW) {
		const uint32_t to = pc_place(there(p));
		if (to + count > PC_STORE) return false;
		for (uint32_t i = 0; i < count; i++) p->store[to + i] = (uint8_t)(p->registers[PC_AX] >> (size == 2 && i % 2 ? 8 : 0));
		p->clock += count / 2 * (to >= 0xA0000 && to < 0xC0000 ? PC_SCREEN_COPY_TAKES : PC_COPY_TAKES);
	} else return false;
	p->registers[PC_DI] = (uint16_t)(p->registers[PC_DI] + count);
	p->registers[PC_CX] = 0;
	return true;
}

static void string(pc *p, const instruction *is)
{
	const bool compares = is->operation >= OP_CMPSB && is->operation <= OP_SCASW;
	if (!is->repeats) { string_once(p, is->operation, is->size); return; }
	if (!p->registers[PC_CX] || string_at_once(p, is->operation, is->size)) return;
	while (p->registers[PC_CX]) {
		string_once(p, is->operation, is->size);
		p->registers[PC_CX]--;
		if (compares && p->zero != (is->repeats == 1)) break;
	}
}

/* ---- all of them ---- */

/* The stack gets everything that is there, and SP as it has been before. */
static void push_all(pc *p)
{
	const uint16_t before = p->registers[PC_SP];
	for (int i = 0; i < 8; i++) pc_push(p, 2, i == PC_SP ? before : p->registers[i]);
}

static void pop_all(pc *p)
{
	for (int i = 7; i >= 0; i--) {
		const uint16_t n = (uint16_t)pc_pop(p, 2);
		if (i != PC_SP) p->registers[i] = n;
	}
}

/* INT: what is at this number in the table at the very beginning of the store. If that is the ROM, it is done at once. */
static uint32_t interrupt(pc *p, int number)
{
	const uint32_t address = pc_load(p, pc_address(0, (unsigned)number * 4), 4);
	if (address >> 16 == PC_ROM) { pc_service(p, (int)(address & 0xFF)); return 0; }
	pc_push(p, 2, pc_flags(p));
	pc_push(p, 4, pc_address(PC_CODE, 0));
	p->interrupts = false;
	return address;
}

uint32_t processor_do(pc *p, const instruction *is)
{
	const int size = is->size;
	const operand *to = &is->to, *from = &is->from;
	uint16_t *r = p->registers;
	bool carry;
	uint32_t n, m;

	switch ((operation)is->operation) {
	case OP_MOV: put(p, to, size, get(p, from, size)); break;
	case OP_ADD: put(p, to, size, sum(p, get(p, to, size), get(p, from, size), 0, size)); break;
	case OP_ADC: put(p, to, size, sum(p, get(p, to, size), get(p, from, size), p->carry, size)); break;
	case OP_SUB: put(p, to, size, difference(p, get(p, to, size), get(p, from, size), 0, size)); break;
	case OP_SBB: put(p, to, size, difference(p, get(p, to, size), get(p, from, size), p->carry, size)); break;
	case OP_AND: put(p, to, size, bits(p, get(p, to, size) & get(p, from, size), size)); break;
	case OP_OR: put(p, to, size, bits(p, get(p, to, size) | get(p, from, size), size)); break;
	case OP_XOR: put(p, to, size, bits(p, get(p, to, size) ^ get(p, from, size), size)); break;
	case OP_CMP: difference(p, get(p, to, size), get(p, from, size), 0, size); break;
	case OP_TEST: bits(p, get(p, to, size) & get(p, from, size), size); break;
	case OP_XCHG: n = get(p, to, size); m = get(p, from, size); put(p, to, size, m); put(p, from, size, n); break;

	case OP_INC: carry = p->carry; put(p, to, size, sum(p, get(p, to, size), 1, 0, size)); p->carry = carry; break;
	case OP_DEC: carry = p->carry; put(p, to, size, difference(p, get(p, to, size), 1, 0, size)); p->carry = carry; break;
	case OP_NOT: put(p, to, size, ~get(p, to, size) & mask(size)); break;
	case OP_NEG: put(p, to, size, difference(p, 0, get(p, to, size), 0, size)); break;
	case OP_MUL: multiply(p, get(p, to, size), false, size); break;
	case OP_DIV: divide(p, get(p, to, size), false, size); break;
	case OP_IDIV: divide(p, get(p, to, size), true, size); break;
	case OP_IMUL:
		if (!is->repeats) { multiply(p, get(p, to, size), true, size); break; }
		{
			const int32_t product = with_sign(get(p, from, 2), 2) * with_sign((uint32_t)to->number, 2);
			r[to->which] = (uint16_t)product;
			p->carry = p->overflow = product != with_sign((uint32_t)product, 2);
		}
		break;
	case OP_SHL: case OP_SAL: case OP_SHR: case OP_SAR: case OP_ROL: case OP_ROR: case OP_RCL: case OP_RCR:
		put(p, to, size, shifted(p, is->operation, get(p, to, size), get(p, from, 1), size));
		break;

	case OP_PUSH: pc_push(p, 2, get(p, to, 2)); break;             /* SP as it has been before. An 8086 has what it is then. */
	case OP_POP: put(p, to, 2, pc_pop(p, 2)); break;
	case OP_LEA: r[to->which] = (uint16_t)address_of(p, from); break;
	case OP_LDS: case OP_LES:
		n = get(p, from, 4);
		r[to->which] = (uint16_t)n;
		p->segments[is->operation == OP_LDS ? PC_DS : PC_ES] = (uint16_t)(n >> 16);
		break;

	case OP_MOVSB: case OP_MOVSW: case OP_STOSB: case OP_STOSW: case OP_LODSB: case OP_LODSW: case OP_CMPSB: case OP_CMPSW:
	case OP_SCASB: case OP_SCASW: case OP_INSB: case OP_INSW: case OP_OUTSB: case OP_OUTSW:
		string(p, is);
		break;

	case OP_IN:
		n = get(p, from, 2);
		m = pc_in(p, (uint16_t)n);
		if (size == 2) m |= (uint32_t)pc_in(p, (uint16_t)(n + 1)) << 8;
		put(p, to, size, m);
		break;
	case OP_OUT:
		n = get(p, to, 2);
		m = get(p, from, size);
		pc_out(p, (uint16_t)n, (uint8_t)m);
		if (size == 2) pc_out(p, (uint16_t)(n + 1), (uint8_t)(m >> 8));
		break;
	case OP_INT: return interrupt(p, to->number & 0xFF);

	case OP_PUSHA: push_all(p); break;
	case OP_POPA: pop_all(p); break;
	case OP_PUSHF: pc_push(p, 2, pc_flags(p)); break;
	case OP_POPF: pc_set_flags(p, (uint16_t)pc_pop(p, 2)); break;
	case OP_CBW: r[PC_AX] = (uint16_t)(int8_t)r[PC_AX]; break;
	case OP_CWD: r[PC_DX] = r[PC_AX] & 0x8000 ? 0xFFFF : 0; break;
	case OP_CLC: p->carry = false; break;
	case OP_STC: p->carry = true; break;
	case OP_CMC: p->carry = !p->carry; break;
	case OP_CLD: p->backwards = false; break;
	case OP_STD: p->backwards = true; break;
	case OP_CLI: p->interrupts = false; break;
	case OP_STI: p->interrupts = true; break;
	case OP_XLAT: set_half(p, 0, pc_load(p, pc_address(p->segments[PC_DS], r[PC_BX] + (r[PC_AX] & 0xFFu)), 1)); break;
	case OP_NOP: break;
	case OP_IRET: pc_pop(p, 4); pc_set_flags(p, (uint16_t)pc_pop(p, 2)); break;   /* and where it goes on is for RETURN */
	case OP_CR0: r[PC_DX] = 0x10; break;                            /* An 80386 that only does what an 8086 does has nothing in there but this. */
	case OPERATION_COUNT: break;
	}
	return 0;
}

bool processor_asks(pc *p, int question)
{
	switch (question) {
	case 0: return p->overflow;
	case 1: return !p->overflow;
	case 2: return p->carry;
	case 3: return !p->carry;
	case 4: return p->zero;
	case 5: return !p->zero;
	case 6: return p->carry || p->zero;
	case 7: return !p->carry && !p->zero;
	case 8: return p->sign;
	case 9: return !p->sign;
	case 10: return p->sign != p->overflow;
	case 11: return p->sign == p->overflow;
	case 12: return p->zero || p->sign != p->overflow;
	case 13: return !p->zero && p->sign == p->overflow;
	case 14: return !p->registers[PC_CX];
	case 15: return --p->registers[PC_CX] != 0;
	case 16: return --p->registers[PC_CX] != 0 && p->zero;
	case 17: return --p->registers[PC_CX] != 0 && !p->zero;
	default: return false;
	}
}

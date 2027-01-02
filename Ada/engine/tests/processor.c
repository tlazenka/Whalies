/*
 * The processor of the PC against the one that this runs on, if that is a descendant of it: the same instruction with the same registers and flags
 * has to leave the same registers and flags. Only those flags are looked at that Intel's manual says something about.
 *
 *     ada_processor_test
 */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "processor.h"

/* The instructions, and which flags count after them: carry, zero, sign and overflow */
#define INSTRUCTIONS(X) \
	X("mov ax, bx", "czso") X("mov al, dh", "czso") X("mov ch, 200", "czso") X("mov si, 65535", "czso") X("xchg ax, di", "czso") X("xchg bl, bh", "czso") \
	X("add ax, bx", "czso") X("add al, bh", "czso") X("add di, 32767", "czso") X("add cl, 128", "czso") \
	X("adc ax, bx", "czso") X("adc dl, cl", "czso") X("adc si, 65535", "czso") X("sub ax, bx", "czso") X("sub ah, al", "czso") X("sub bx, 1", "czso") \
	X("sbb dx, cx", "czso") X("sbb bl, dl", "czso") X("sbb ax, 0", "czso") X("cmp ax, bx", "czso") X("cmp cl, ch", "czso") X("cmp dx, 32768", "czso") \
	X("and ax, bx", "czso") X("and al, 15", "czso") X("or dx, si", "czso") X("or bh, bl", "czso") X("xor ax, di", "czso") X("xor cl, cl", "czso") \
	X("test ax, bx", "czso") X("test dl, 1", "czso") X("inc ax", "czso") X("inc dh", "czso") X("dec di", "czso") X("dec bl", "czso") \
	X("not ax", "czso") X("not cl", "czso") X("neg bx", "czso") X("neg dh", "czso") \
	X("mul bx", "co") X("mul cl", "co") X("imul bx", "co") X("imul dh", "co") X("imul cx, si, 320", "co") X("imul ax, 7", "co") \
	X("div bx", "") X("div cl", "") X("idiv bx", "") X("idiv cl", "") X("cbw", "czso") X("cwd", "czso") \
	X("shl ax, 1", "czso") X("shl bl, 1", "czso") X("shl ax, 7", "czs") X("shl dh, 3", "czs") X("shl ax, cl", "zs") \
	X("shr ax, 1", "czso") X("shr bl, 1", "czso") X("shr si, 9", "czs") X("shr dl, 2", "czs") X("shr bx, cl", "zs") \
	X("sar ax, 1", "czso") X("sar bl, 1", "czso") X("sar di, 11", "czs") X("sar dh, 5", "czs") X("sar dx, cl", "zs") \
	X("rol ax, 1", "czso") X("rol bl, 1", "czso") X("rol ax, 5", "czs") X("rol bx, cl", "zs") X("ror dx, 1", "czso") X("ror dh, 1", "czso") X("ror si, cl", "zs") \
	X("rcl ax, 1", "czso") X("rcl bl, 1", "czso") X("rcl di, 4", "czs") X("rcl bx, cl", "czs") X("rcr ax, 1", "czso") X("rcr dl, 1", "czso") X("rcr dx, cl", "czs") \
	X("clc", "czso") X("stc", "czso") X("cmc", "czso")

enum { REGISTERS = 6, CARRY = 1, ZERO = 1 << 6, SIGN = 1 << 7, OVERFLOWS = 1 << 11, ALL = CARRY | ZERO | SIGN | OVERFLOWS };
static const int which[REGISTERS] = { PC_AX, PC_BX, PC_CX, PC_DX, PC_SI, PC_DI };
static const char *const names[REGISTERS] = { "AX", "BX", "CX", "DX", "SI", "DI" };

typedef struct { uint16_t registers[REGISTERS]; uint64_t flags; } state;

#if defined __x86_64__ && (defined __GNUC__ || defined __clang__)
enum { IS_HERE = true };

static sigjmp_buf refused;
static void refuse(int number) { (void)number; siglongjmp(refused, 1); }

/* What is right below the stack belongs to the function around this, so the flags go further down. */
#define DO_IT(text, flags_that_count) \
	if (i++ == number) \
		__asm__ volatile("leaq -256(%%rsp), %%rsp\n\tpushq %[flags]\n\tpopfq\n\t" \
		                 ".intel_syntax noprefix\n\t" text "\n\t.att_syntax prefix\n\t" \
		                 "pushfq\n\tpopq %[flags]\n\tleaq 256(%%rsp), %%rsp" \
		                 : "+a"(r[0]), "+b"(r[1]), "+c"(r[2]), "+d"(r[3]), "+S"(r[4]), "+D"(r[5]), [flags] "+r"(s->flags) : : "cc", "memory");

/* False: it would divide by nothing, or there is no room for the result. */
static bool on_this_one(int number, state *s)
{
	uint16_t *r = s->registers;
	int i = 0;
	if (sigsetjmp(refused, 1)) return false;
	INSTRUCTIONS(DO_IT)
	return true;
}

static void begin(void) { sigaction(SIGFPE, &(struct sigaction){ .sa_handler = refuse }, NULL); }
#else
enum { IS_HERE = false };
static bool on_this_one(int number, state *s) { (void)number; (void)s; return false; }
static void begin(void) { }
#endif

static bool on_the_pc(pc *p, const instruction *is, state *s)
{
	for (int i = 0; i < REGISTERS; i++) p->registers[which[i]] = s->registers[i];
	pc_set_flags(p, (uint16_t)s->flags);
	p->over = false;
	processor_do(p, is);
	for (int i = 0; i < REGISTERS; i++) s->registers[i] = p->registers[which[i]];
	s->flags = pc_flags(p);
	return !p->over;
}

static uint32_t random_number(void)
{
	static uint32_t n = 1;
	n ^= n << 13;
	n ^= n >> 17;
	return n ^= n << 5;
}

/* Every other one is where something changes. */
static uint16_t some_number(void)
{
	static const uint16_t edges[] = { 0, 1, 2, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0x8001, 0xFF00, 0xFF80, 0xFFFE, 0xFFFF };
	return random_number() & 0x100 ? (uint16_t)(random_number() >> 8) : edges[random_number() % (sizeof edges / sizeof *edges)];
}

static uint64_t flags_in(const char *letters)
{
	return (strchr(letters, 'c') ? CARRY : 0) | (strchr(letters, 'z') ? ZERO : 0) | (strchr(letters, 's') ? SIGN : 0) | (strchr(letters, 'o') ? OVERFLOWS : 0);
}

static void show(const char *what, const state *s)
{
	printf("  %-16s", what);
	for (int i = 0; i < REGISTERS; i++) printf(" %s %04x", names[i], s->registers[i]);
	printf("  %c%c%c%c\n", s->flags & CARRY ? 'c' : '-', s->flags & ZERO ? 'z' : '-', s->flags & SIGN ? 's' : '-', s->flags & OVERFLOWS ? 'o' : '-');
}

int main(void)
{
	static const struct { const char *text, *flags; } all[] = {
#define NAMED(text, flags) { text, flags },
		INSTRUCTIONS(NAMED)
	};
	enum { COUNT = sizeof all / sizeof *all, TIMES = 20000 };
	pc *p = pc_new(0);
	int wrong = 0;
	if (!p) return 2;
	if (!IS_HERE) { puts("This processor has other instructions, so there is nothing to compare with."); return 0; }
	begin();
	for (int i = 0; i < COUNT; i++) {
		char why[200];
		instruction is;
		if (!processor_read(all[i].text, &is, why, sizeof why)) { printf("%s: %s\n", all[i].text, why); wrong++; continue; }
		const uint64_t count = flags_in(all[i].flags);
		for (int n = 0; n < TIMES; n++) {
			state before = { { 0 }, 0 }, here, there;
			for (int r = 0; r < REGISTERS; r++) before.registers[r] = some_number();
			before.flags = 2 | (random_number() >> 4 & ALL);
			/* A product or a quotient can be had more often if the upper half is small. */
			if (!*all[i].flags && n % 2) before.registers[3] = (uint16_t)(before.registers[3] & 7);
			here = there = before;
			const bool done_here = on_this_one(i, &here), done_there = on_the_pc(p, &is, &there);
			if (done_here == done_there && (!done_here || (!memcmp(here.registers, there.registers, sizeof here.registers) && !((here.flags ^ there.flags) & count)))) continue;
			printf("%s\n", all[i].text);
			show("before", &before);
			show(done_here ? "here" : "here it refuses", &here);
			show(done_there ? "on the PC" : "the PC refuses", &there);
			wrong++;
			break;
		}
	}
	pc_free(p);
	printf("%d of %d instructions do the same here and on the PC, %d times each\n", COUNT - wrong, COUNT, TIMES);
	return wrong > 0;
}

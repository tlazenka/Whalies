/*
 * The parts of the PC beside its processor: the store, the screen, the keyboard, the clock, and what the BIOS and DOS do (see pc.h).
 */
#include "pc.h"

#include <stdlib.h>
#include <string.h>

/* How long the beam takes, in nanoseconds: there are 31,469 lines in a second, and 449 of them are for a picture. 400 can be seen, two for
 * each row of points. 35 come before them, 12 after them, and in the last two the beam goes back up. */
enum {
	LINE_TAKES = 31778, LINE_SEEN_TAKES = 25422,
	TOP = 35 * LINE_TAKES, BOTTOM = TOP + 400 * LINE_TAKES, BACK = BOTTOM + 12 * LINE_TAKES, PICTURE_TAKES = BACK + 2 * LINE_TAKES
};

/* The timer counts to 65536, 1,193,182 times in a second. */
enum { TICK_TAKES = 54925401, KEY_TAKES = 1000000, PORT_TAKES = 1000, IDLE_TAKES = 1000000 };

/* Where the BIOS keeps something, in its segment */
enum {
	SHIFTS = 0x17, FIRST_KEY = 0x1A, LAST_KEY = 0x1C, KEYS = 0x1E, KEYS_END = 0x3E, MODE = 0x49, COLUMNS = 0x4A, CURSOR = 0x50,
	CURSOR_LINES = 0x60, TICKS = 0x6C
};

static uint32_t bios(int offset) { return pc_address(PC_BIOS, (unsigned)offset); }

/* ---- colours ---- */

/* The 256 colours that the BIOS begins with: 16 of old, 16 from black to white, and 24 from blue round to blue, each in three strengths, and
 * in three that are paler. The last eight are black. */
static void usual_colours(pc *p)
{
	static const uint8_t old[16][3] = {
		{ 0, 0, 0 }, { 0, 0, 42 }, { 0, 42, 0 }, { 0, 42, 42 }, { 42, 0, 0 }, { 42, 0, 42 }, { 42, 21, 0 }, { 42, 42, 42 },
		{ 21, 21, 21 }, { 21, 21, 63 }, { 21, 63, 21 }, { 21, 63, 63 }, { 63, 21, 21 }, { 63, 21, 63 }, { 63, 63, 21 }, { 63, 63, 63 },
	};
	static const uint8_t greys[16] = { 0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63 };
	static const uint8_t steps[3][3][5] = {
		{ { 0, 16, 31, 47, 63 }, { 31, 39, 47, 55, 63 }, { 45, 49, 54, 58, 63 } },
		{ { 0, 7, 14, 21, 28 }, { 14, 17, 21, 24, 28 }, { 20, 22, 24, 26, 28 } },
		{ { 0, 4, 8, 12, 16 }, { 8, 10, 12, 14, 16 }, { 11, 12, 13, 15, 16 } },
	};
	memset(p->colours, 0, sizeof p->colours);
	memcpy(p->colours, old, sizeof old);
	for (int i = 0; i < 16; i++) memset(p->colours[16 + i], greys[i], 3);
	for (int i = 0; i < 216; i++) {
		const uint8_t *step = steps[i / 72][i % 72 / 24];
		const int hue = i % 24, part = hue / 4, at = hue % 4;
		/* Six parts, and in each of them one of the three goes up or down, while the others stay. */
		static const int changes[6] = { 0, 2, 1, 0, 2, 1 }, high[6][3] = { { 0, 0, 1 }, { 1, 0, 1 }, { 1, 0, 0 }, { 1, 1, 0 }, { 0, 1, 0 }, { 0, 1, 1 } };
		for (int c = 0; c < 3; c++) p->colours[32 + i][c] = step[high[part][c] ? 4 : 0];
		p->colours[32 + i][changes[part]] = step[part % 2 ? 4 - at : at];
	}
}

/* ---- on and off ---- */

static void set_mode(pc *p, int mode, bool keeps)
{
	const bool letters = mode != 0x13;
	p->mode = letters ? 3 : 0x13;
	if (!keeps) {
		if (letters) for (uint32_t i = 0; i < 0x8000; i += 2) { p->store[0xB8000 + i] = ' '; p->store[0xB8001 + i] = 7; }
		else memset(p->store + 0xA0000, 0, 0x10000);
	}
	usual_colours(p);
	pc_store(p, bios(MODE), 1, p->mode);
	pc_store(p, bios(COLUMNS), 2, letters ? 80 : 40);
	pc_store(p, bios(CURSOR), 2, 0);
	pc_store(p, bios(CURSOR_LINES), 2, 0x0D0E);
}

pc *pc_new(uint32_t today)
{
	pc *p = calloc(1, sizeof *p);
	if (!p) return NULL;
	p->store = calloc(1, PC_STORE);
	if (!p->store) { free(p); return NULL; }
	p->today = today;
	p->interrupts = true;
	p->segments[PC_CS] = PC_CODE;
	p->segments[PC_DS] = p->segments[PC_ES] = PC_DATA;
	p->segments[PC_SS] = PC_STACK;
	p->registers[PC_SP] = PC_STACK_SIZE;
	for (unsigned i = 0; i < 256; i++) pc_store(p, pc_address(0, i * 4), 4, pc_address(PC_ROM, i));
	pc_store(p, bios(FIRST_KEY), 2, KEYS);
	pc_store(p, bios(LAST_KEY), 2, KEYS);
	pc_store(p, bios(TICKS), 4, (uint32_t)((uint64_t)today * 10000000 / TICK_TAKES));
	set_mode(p, 3, false);
	p->clock = 0;
	p->due = p->tick_due = TICK_TAKES;
	return p;
}

void pc_free(pc *p)
{
	if (p) free(p->store);
	free(p);
}

bool pc_put(pc *p, unsigned segment, const void *bytes, size_t size)
{
	const uint32_t at = pc_place(pc_address(segment, 0));
	if (size > 0x10000 || at + size > PC_STORE) return false;
	memcpy(p->store + at, bytes, size);
	return true;
}

/* As DOS has it: how long it is, a blank, the text, and the end of the line */
bool pc_give(pc *p, const char *text)
{
	const size_t n = strlen(text);
	uint8_t *at = p->store + pc_place(pc_address(PC_GIVEN, 128));
	if (n > 125) return false;
	at[0] = (uint8_t)(n ? n + 1 : 0);
	at[1] = ' ';
	memcpy(at + 2, text, n);
	at[n ? n + 2 : 1] = '\r';
	return true;
}

/* ---- the store ---- */

void pc_copy(pc *p, uint32_t to, uint32_t from, uint32_t size)
{
	const uint32_t t = pc_place(to), f = pc_place(from);
	if (t + size > PC_STORE || f + size > PC_STORE || (f < t && t < f + size))
		for (uint32_t i = 0; i < size; i++) p->store[(t + i) & (PC_STORE - 1)] = p->store[(f + i) & (PC_STORE - 1)];
	else memmove(p->store + t, p->store + f, size);
	p->clock += (size + 1) / 2 * (t >= 0xA0000 && t < 0xC0000 ? PC_SCREEN_COPY_TAKES : PC_COPY_TAKES);
}

void pc_push(pc *p, int size, uint32_t n)
{
	p->registers[PC_SP] = (uint16_t)(p->registers[PC_SP] - size);
	pc_store(p, pc_address(p->segments[PC_SS], p->registers[PC_SP]), size, n);
}

uint32_t pc_pop(pc *p, int size)
{
	const uint32_t n = pc_load(p, pc_address(p->segments[PC_SS], p->registers[PC_SP]), size);
	p->registers[PC_SP] = (uint16_t)(p->registers[PC_SP] + size);
	return n;
}

uint16_t pc_flags(const pc *p)
{
	return (uint16_t)(2 | p->carry | p->zero << 6 | p->sign << 7 | p->interrupts << 9 | p->backwards << 10 | p->overflow << 11);
}

void pc_set_flags(pc *p, uint16_t flags)
{
	p->carry = flags & 1;
	p->zero = flags & 1 << 6;
	p->sign = flags & 1 << 7;
	p->interrupts = flags & 1 << 9;
	p->backwards = flags & 1 << 10;
	p->overflow = flags & 1 << 11;
}

/* ---- hardware ---- */

/* Where the beam is: bit 0 if nothing can be seen now, and bit 3 while it is on its way back up. Whoever waits for it asks again and again.
 * After the first answer the time goes on to where the next one is different, as nothing else can happen before. */
static uint8_t beam(pc *p)
{
	for (;;) {
		const uint64_t at = p->clock % PICTURE_TAKES, in_line = at % LINE_TAKES;
		const bool seen = at >= TOP && at < BOTTOM, back = at >= BACK;
		const uint8_t says = (uint8_t)((!seen || in_line >= LINE_SEEN_TAKES) | back << 3);
		if (!p->polled) { p->polled = true; return says; }
		p->polled = false;
		if (seen) p->clock += (in_line >= LINE_SEEN_TAKES ? LINE_TAKES : LINE_SEEN_TAKES) - in_line;
		else p->clock += (at < TOP ? TOP : back ? PICTURE_TAKES : BACK) - at;
	}
}

uint8_t pc_in(pc *p, uint16_t port)
{
	uint8_t n = 0xFF;
	p->clock += PORT_TAKES;
	if (port == 0x3DA) return beam(p);
	p->polled = false;
	switch (port) {
	case 0x60: n = p->scan; break;
	case 0x61: n = p->speaker; break;
	case 0x3C8: n = (uint8_t)(p->write_colour / 3); break;
	case 0x3C9: n = p->colours[p->read_colour / 3][p->read_colour % 3]; p->read_colour = (p->read_colour + 1) % 768; break;
	}
	return n;
}

void pc_out(pc *p, uint16_t port, uint8_t n)
{
	p->clock += PORT_TAKES;
	p->polled = false;
	switch (port) {
	case 0x61: p->speaker = n; break;
	case 0x3C7: p->read_colour = n * 3; break;
	case 0x3C8: p->write_colour = n * 3; break;
	case 0x3C9: p->colours[p->write_colour / 3][p->write_colour % 3] = n & 63; p->write_colour = (p->write_colour + 1) % 768; break;
	}
}

/* ---- the picture ---- */

uint32_t pc_colour(const pc *p, int which)
{
	uint32_t n = 0xFF000000;
	for (int i = 0; i < 3; i++) n |= (uint32_t)(p->colours[which][i] << 2 | p->colours[which][i] >> 4) << 8 * i;
	return n;
}

void pc_picture(const pc *p, uint32_t *to)
{
	uint32_t colours[256];
	for (int i = 0; i < 256; i++) colours[i] = pc_colour(p, i);
	for (int i = 0; i < PC_WIDE * PC_HIGH; i++) to[i] = colours[p->store[0xA0000 + i]];
}

bool pc_paint(pc *p, uint32_t *to)
{
	const uint64_t since = p->painted;
	uint32_t colours[256];
	bool whole = false;
	for (int i = 0; i < 256; i++) colours[i] = pc_colour(p, i);
	for (int y = 0; y < PC_HIGH; y++) {
		const uint64_t first = TOP + (uint64_t)y * 2 * LINE_TAKES;
		if (p->clock < first || p->clock - (p->clock - first) % PICTURE_TAKES <= since) continue;      /* The beam has last been there before. */
		for (int x = 0; x < PC_WIDE; x++) to[y * PC_WIDE + x] = colours[p->store[0xA0000 + y * PC_WIDE + x]];
		whole = whole || y == PC_HIGH - 1;
	}
	p->painted = p->clock;
	return whole;
}

int pc_cursor(const pc *p)
{
	const uint32_t cursor = pc_load(p, bios(CURSOR), 2);
	const bool seen = p->mode == 3 && !(pc_load(p, bios(CURSOR_LINES), 2) >> 8 & 0x20);
	return seen ? (int)(cursor >> 8) * PC_COLUMNS + (int)(cursor & 0xFF) : -1;
}

/* ---- the keyboard ---- */

bool pc_key(pc *p, uint8_t scan)
{
	if (p->pressed_count == sizeof p->pressed) return false;
	if (!p->pressed_count && p->key_due < p->clock) p->key_due = p->clock;
	p->pressed[(p->first_pressed + p->pressed_count++) % sizeof p->pressed] = scan;
	if (p->key_due < p->due) p->due = p->key_due;
	return true;
}

/* What is on a key in the United States, by its number, and what it is with Shift */
static const char on_keys[2][59] = {
	"\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ",
	"\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ",
};

/* What the BIOS does when a key goes down or up: it remembers Shift, Ctrl and Alt, and keeps what has been typed until somebody reads it. */
static void typed(pc *p)
{
	const uint8_t key = p->scan & 0x7F;
	const bool down = key == p->scan;
	const int shift = key == 42 ? 2 : key == 54 ? 1 : key == 29 ? 4 : key == 56 ? 8 : 0;
	uint32_t shifts = pc_load(p, bios(SHIFTS), 1);
	if (p->scan >= 0xE0) return;
	if (shift) { pc_store(p, bios(SHIFTS), 1, down ? shifts | (uint32_t)shift : shifts & ~(uint32_t)shift); return; }
	if (!down) return;
	const uint32_t last = pc_load(p, bios(LAST_KEY), 2), next = last + 2 >= KEYS_END ? KEYS : last + 2;
	const char letter = key < sizeof on_keys[0] ? on_keys[shifts & 3 ? 1 : 0][key] : 0;
	if (next == pc_load(p, bios(FIRST_KEY), 2)) return;
	pc_store(p, bios((int)last), 2, (uint32_t)key << 8 | (shifts & 8 ? 0 : (uint8_t)letter));
	pc_store(p, bios(LAST_KEY), 2, next);
}

/* ---- the BIOS and DOS ---- */

static uint8_t low(uint16_t r) { return (uint8_t)r; }
static uint8_t high(uint16_t r) { return (uint8_t)(r >> 8); }

/* A letter where the cursor is, and that goes on. At the end of the last line everything goes up. */
static void write_letter(pc *p, uint8_t letter)
{
	uint32_t cursor = pc_load(p, bios(CURSOR), 2), column = cursor & 0xFF, row = cursor >> 8;
	if (p->writes) p->writes(p->writes_to, (char)letter);
	if (p->mode != 3) return;
	if (letter == '\r') column = 0;
	else if (letter == '\n') row++;
	else if (letter == '\b') column -= column > 0;
	else if (letter != 7) p->store[0xB8000 + (row * 80 + column++) * 2] = letter;
	if (column == 80) { column = 0; row++; }
	if (row == 25) {
		memmove(p->store + 0xB8000, p->store + 0xB8000 + 160, 24 * 160);
		for (int i = 0; i < 80; i++) { p->store[0xB8000 + 24 * 160 + i * 2] = ' '; p->store[0xB8001 + 24 * 160 + i * 2] = 7; }
		row = 24;
	}
	pc_store(p, bios(CURSOR), 2, row << 8 | column);
}

static void video(pc *p)
{
	uint16_t *r = p->registers;
	switch (high(r[PC_AX])) {
	case 0x00: set_mode(p, r[PC_AX] & 0x7F, r[PC_AX] & 0x80); break;
	case 0x01: pc_store(p, bios(CURSOR_LINES), 2, r[PC_CX]); break;
	case 0x02: pc_store(p, bios(CURSOR), 2, r[PC_DX]); break;
	case 0x03: r[PC_DX] = (uint16_t)pc_load(p, bios(CURSOR), 2); r[PC_CX] = (uint16_t)pc_load(p, bios(CURSOR_LINES), 2); break;
	case 0x0E: write_letter(p, low(r[PC_AX])); break;
	case 0x0F: r[PC_AX] = (uint16_t)(pc_load(p, bios(COLUMNS), 1) << 8 | p->mode); r[PC_BX] &= 0xFF; break;
	case 0x1A: if (!low(r[PC_AX])) { r[PC_AX] = 0x1A; r[PC_BX] = 8; } break;      /* a VGA with a screen in colour */
	}
}

/* The next key that has been typed: it stays for whoever only looks. If there is none, whoever looks has time. */
static bool next_key(pc *p, bool takes)
{
	const uint32_t first = pc_load(p, bios(FIRST_KEY), 2);
	if (first == pc_load(p, bios(LAST_KEY), 2)) { p->clock += IDLE_TAKES; return false; }
	p->registers[PC_AX] = (uint16_t)pc_load(p, bios((int)first), 2);
	if (takes) pc_store(p, bios(FIRST_KEY), 2, first + 2 >= KEYS_END ? KEYS : first + 2);
	return true;
}

static void dos(pc *p)
{
	uint16_t *r = p->registers;
	const uint64_t now = p->today + p->clock / 10000000;              /* hundredths of a second since midnight */
	p->carry = false;
	switch (high(r[PC_AX])) {
	case 0x02: write_letter(p, low(r[PC_DX])); break;
	case 0x09:
		for (uint32_t i = 0, c; i < 0x10000 && (c = pc_load(p, pc_address(p->segments[PC_DS], r[PC_DX] + i), 1)) != '$'; i++) write_letter(p, (uint8_t)c);
		break;
	case 0x25: pc_store(p, pc_address(0, low(r[PC_AX]) * 4u), 4, pc_address(p->segments[PC_DS], r[PC_DX])); break;
	case 0x2C:
		r[PC_CX] = (uint16_t)(now / 360000 % 24 << 8 | now / 6000 % 60);
		r[PC_DX] = (uint16_t)(now / 100 % 60 << 8 | now % 100);
		break;
	case 0x30: r[PC_AX] = 5; break;
	case 0x35: {
		const uint32_t address = pc_load(p, pc_address(0, low(r[PC_AX]) * 4u), 4);
		r[PC_BX] = (uint16_t)address;
		p->segments[PC_ES] = (uint16_t)(address >> 16);
		break;
	}
	case 0x4C: p->over = true; p->code = low(r[PC_AX]); break;
	default: p->carry = true; r[PC_AX] = 1;                           /* There is no such thing here, and no files. */
	}
}

void pc_service(pc *p, int number)
{
	uint16_t *r = p->registers;
	p->polled = false;
	switch (number) {
	case 0x08: pc_store(p, bios(TICKS), 4, (pc_load(p, bios(TICKS), 4) + 1) % 0x1800B0); break;
	case 0x09: typed(p); break;
	case 0x10: video(p); break;
	case 0x15:
		p->carry = high(r[PC_AX]) != 0x86;
		if (!p->carry) p->clock += ((uint64_t)r[PC_CX] << 16 | r[PC_DX]) * 1000;
		break;
	case 0x16:
		if (high(r[PC_AX]) == 0) p->waits = !next_key(p, true);
		else if (high(r[PC_AX]) == 1) p->zero = !next_key(p, false);
		else if (high(r[PC_AX]) == 2) r[PC_AX] = (uint16_t)((r[PC_AX] & 0xFF00) | pc_load(p, bios(SHIFTS), 1));
		break;
	case 0x1A:
		if (high(r[PC_AX]) == 0) { const uint32_t n = pc_load(p, bios(TICKS), 4); r[PC_CX] = (uint16_t)(n >> 16); r[PC_DX] = (uint16_t)n; r[PC_AX] = 0; }
		break;
	case 0x20: p->over = true; break;
	case 0x21: dos(p); break;
	}
}

int pc_interrupt(pc *p)
{
	int number = -1;
	if (!p->interrupts) return -1;
	if (p->clock >= p->tick_due) {
		number = 0x08;
		p->tick_due += TICK_TAKES;
	} else if (p->pressed_count && p->clock >= p->key_due) {
		number = 0x09;
		p->scan = p->pressed[p->first_pressed];
		p->first_pressed = (p->first_pressed + 1) % (int)sizeof p->pressed;
		p->pressed_count--;
		p->key_due += KEY_TAKES;                                  /* Those that have been said while a program waited come one after the other. */
	}
	p->due = p->pressed_count && p->key_due < p->tick_due ? p->key_due : p->tick_due;
	return number;
}

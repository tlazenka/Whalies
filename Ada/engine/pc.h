/*
 * A PC, as far as programs in Turbo Pascal reach for one (see store.h): a store of a megabyte, the registers of its processor, a screen,
 * a keyboard and a clock.
 *
 * Nothing is drawn here, and nobody is asked for the time. Whoever has a window takes the picture from here, tells which keys go down and
 * up, and says how far the clock may go (see engine_run() in engine.h). So with the same keys at the same times a game is the same again.
 *
 * What the parts do is after: Intel, "iAPX 286 Programmer's Reference Manual" (1985), for the processor, and IBM, "Personal System/2 and
 * Personal Computer BIOS Interface Technical Reference" (1987), and its manual for the hardware, for the rest.
 */
#ifndef ADA_ENGINE_PC_H
#define ADA_ENGINE_PC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PC_STORE = 0x100000 };

/* The registers, in the order in which the processor counts them */
enum { PC_AX, PC_CX, PC_DX, PC_BX, PC_SP, PC_BP, PC_SI, PC_DI };
enum { PC_ES, PC_CS, PC_SS, PC_DS };

/* The segments, and what is in them. A subprogram has the offset that is its number, so it can have an address, though there is nothing. */
enum {
	PC_BIOS = 0x0040,              /* what the BIOS keeps, such as the keys that nobody has read yet */
	PC_GIVEN = 0x0FF0,             /* what DOS has for the program: from byte 128 on what it has been given when it was started */
	PC_CODE = 0x1000,
	PC_TEXTS = 0x1100,             /* the texts in quotes */
	PC_DATA = 0x2100,              /* constants with a type, and variables */
	PC_STACK = 0x3100, PC_STACK_SIZE = 0x4000,
	PC_HEAP = 0x3500,
	PC_SCREEN = 0xA000,            /* 320 by 200 points, a byte each */
	PC_LETTERS = 0xB800,           /* 80 by 25 letters, each with a byte for its colours */
	PC_EXTRA = 0xD000,             /* room for a ROM that somebody has put in: see pc_put() */
	PC_ROM = 0xF000                /* what answers to an interrupt by itself has its number for an offset */
};

typedef struct {
	uint8_t *store;
	uint16_t registers[8], segments[4];
	bool carry, zero, sign, overflow, backwards, interrupts;
	uint64_t clock;                /* in nanoseconds since it has been switched on */
	uint64_t due;                  /* when something happens next that the program hasn't asked for: a tick of the timer, or a key */

	/* the screen */
	uint8_t mode;                  /* 3 for letters, and 0x13 for points */
	uint8_t colours[256][3];       /* red, green and blue, from 0 to 63 */
	int read_colour, write_colour; /* three times the colour, and which part of it is next */
	bool polled;                   /* the last thing that the program has done with the hardware was to ask where the beam is */
	uint64_t painted;              /* up to this time pc_paint() has followed the beam */

	/* the keyboard */
	uint8_t scan;                  /* what it has said last */
	uint8_t pressed[64];           /* and what it still has to say */
	int first_pressed, pressed_count;
	uint64_t key_due;

	uint64_t tick_due;
	uint32_t today;                /* when it was switched on, in hundredths of a second since midnight */
	uint8_t speaker;
	void (*writes)(void *to, char letter);      /* hears every letter that the program writes by DOS or the BIOS. NULL: nobody does. */
	void *writes_to;
	bool waits;                    /* the program wants a key, and there is none. So it asks for it again. */
	bool over;                     /* the program has ended by itself, */
	uint8_t code;                  /* and with this number */
} pc;

/* NULL: there isn't enough memory. */
pc *pc_new(uint32_t today);
void pc_free(pc *p);

/* Before a program begins: bytes at the beginning of a segment, such as those of a ROM, and what the program is given. False: there is no room for it. */
bool pc_put(pc *p, unsigned segment, const void *bytes, size_t size);
bool pc_give(pc *p, const char *text);

/* What the keyboard says: the number of a key, and 128 more if that has gone up. False: it has too much to say already. */
bool pc_key(pc *p, uint8_t scan);

/* The picture of 320 by 200 points. Each has red in its lowest byte, then green and blue, and 255 in the highest. While there are letters
 * (mode 3), they are in the store from PC_LETTERS on, and whoever shows them has a font for that. */
enum { PC_WIDE = 320, PC_HIGH = 200, PC_COLUMNS = 80, PC_ROWS = 25 };
uint32_t pc_colour(const pc *p, int which);
void pc_picture(const pc *p, uint32_t *to);

/* The same as the beam paints it: every row as it was when the beam got there, for what has passed since the last time. So a program that
 * keeps out of the beam's way is seen without half a picture, as on the PC. True: the beam has been at the bottom, and the picture is whole. */
bool pc_paint(pc *p, uint32_t *to);

/* Which of the 2,000 letters the cursor is at, or -1 if nobody can see it */
int pc_cursor(const pc *p);

/* ---- for the machine ---- */

/* So long things take, in nanoseconds. With that of a card it is a fast PC of its time, and the screen is as slow as it was. */
enum { PC_CARD_TAKES = 20, PC_SCREEN_TAKES = 1000, PC_SCREEN_COPY_TAKES = 400, PC_COPY_TAKES = 12 };

/* Where an address is in the store: a segment begins every 16 bytes. */
static inline uint32_t pc_place(uint32_t address) { return ((address >> 12 & 0xFFFF0) + (address & 0xFFFF)) & (PC_STORE - 1); }
static inline uint32_t pc_address(unsigned segment, unsigned offset) { return (uint32_t)(segment & 0xFFFF) << 16 | (offset & 0xFFFF); }

static inline uint32_t pc_load(const pc *p, uint32_t address, int size)
{
	const uint32_t at = pc_place(address);
	uint32_t n = p->store[at];
	for (int i = 1; i < size; i++) n |= (uint32_t)p->store[(at + (uint32_t)i) & (PC_STORE - 1)] << 8 * i;
	return n;
}

static inline void pc_store(pc *p, uint32_t address, int size, uint32_t n)
{
	const uint32_t at = pc_place(address);
	if (at >= 0xA0000 && at < 0xC0000) p->clock += PC_SCREEN_TAKES;
	for (int i = 0; i < size; i++, n >>= 8) p->store[(at + (uint32_t)i) & (PC_STORE - 1)] = (uint8_t)n;
}

void pc_copy(pc *p, uint32_t to, uint32_t from, uint32_t size);
void pc_push(pc *p, int size, uint32_t n);
uint32_t pc_pop(pc *p, int size);

/* Hardware: what a program reads from a port, and what it writes there */
uint8_t pc_in(pc *p, uint16_t port);
void pc_out(pc *p, uint16_t port, uint8_t n);

/* The flags in one word, as they are on the stack */
uint16_t pc_flags(const pc *p);
void pc_set_flags(pc *p, uint16_t flags);

/* Does what the BIOS or DOS does for an interrupt. */
void pc_service(pc *p, int number);

/* Which interrupt is due, or -1. Whoever asks has to see to it. */
int pc_interrupt(pc *p);

#endif

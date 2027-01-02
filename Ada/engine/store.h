/*
 * The cards for a store, in which every byte has an address, and for the processor beside it. Programs in Turbo Pascal need them.
 *
 * This list goes on where cards.h ends, and has the same columns. That one is written by Idris. These are only in C so far.
 *
 * An address is a number: a segment times 65536, and an offset in it. What is called a word has 16 bits, and a long one has 32. In the
 * column for what is written on a card, I is an instruction of the processor in quotes, or for CONDITION what it asks of the flags.
 */
#ifndef CARD
#define CARD(name, written, takes, leaves, follows)
#endif

CARD (LOAD_ADDRESS,     "N",  "",   "N", 1)    /* of what is so far into the data of the program */
CARD (LOCAL_ADDRESS,    "N",  "",   "N", 1)    /* of what is so far above the frame of the subprogram that is being done, or below it */
CARD (OFFSET,           "N",  "N",  "N", 1)    /* an address so many bytes further on */
CARD (INDEX,            "NN", "NN", "N", 1)    /* an address, and on top which one: on by that minus the first number, times the second */
CARD (LOAD_BYTE,        "",   "N",  "N", 1)    /* what is at an address: from 0 to 255 */
CARD (LOAD_SHORT,       "",   "N",  "N", 1)    /* from -128 to 127 */
CARD (LOAD_WORD,        "",   "N",  "N", 1)    /* from 0 to 65535 */
CARD (LOAD_INTEGER,     "",   "N",  "N", 1)    /* from -32768 to 32767 */
CARD (LOAD_LONG,        "",   "N",  "N", 1)
CARD (LOAD_POINTER,     "",   "N",  "N", 1)    /* an address that is kept at this one */
CARD (LOAD_TRUTH,       "",   "N",  "T", 1)
CARD (STORE_BYTE,       "",   "NN", "",  1)    /* an address, and on top what is to be there */
CARD (STORE_WORD,       "",   "NN", "",  1)
CARD (STORE_LONG,       "",   "NN", "",  1)
CARD (STORE_TRUTH,      "",   "TN", "",  1)
CARD (COPY_BLOCK,       "N",  "NN", "",  1)    /* where to, and on top from where: so many bytes */
CARD (WRAP,             "NN", "N",  "N", 1)    /* into this range, as often round as it takes */
CARD (TRUTH_NUMBER,     "",   "T",  "N", 1)    /* 1 or 0 */
CARD (AND_BITS,         "",   "NN", "N", 1)
CARD (OR_BITS,          "",   "NN", "N", 1)
CARD (XOR_BITS,         "",   "NN", "N", 1)
CARD (SHIFT_LEFT,       "",   "NN", "N", 1)
CARD (SHIFT_RIGHT,      "",   "NN", "N", 1)
CARD (PUSH_WORD,        "",   "N",  "",  1)    /* onto the stack in the store, where a subprogram finds what it is given */
CARD (PUSH_LONG,        "",   "N",  "",  1)
CARD (CALL,             "F",  "x",  "y", 1)
CARD (CALL_ADDRESS,     "",   "N",  "",  1)
CARD (ENTER,            "N",  "",   "",  1)    /* a frame with room for so many bytes */
CARD (LEAVE,            "N",  "",   "",  1)    /* and away with it, and with so many bytes of what has been given */
CARD (SUBPROGRAM_ADDRESS, "F", "",  "N", 1)
CARD (INSTRUCT,         "I",  "",   "",  1)
CARD (CONDITION,        "I",  "",   "T", 1)
CARD (LOAD_REGISTER,    "N",  "",   "N", 1)    /* AX, CX, DX, BX, SP, BP, SI and DI are 0 to 7 */
CARD (STORE_REGISTER,   "N",  "N",  "",  1)

#undef CARD

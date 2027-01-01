/*
 * The cards of Ada's machine, and what they can raise.
 *
 * Idris has written this, from Idris/src/Engine/Cards.idr. To change something, change it there, and then: make -C Idris gen
 *
 *     CARD (name, what is written on it, what it takes from the stack, what it leaves there, whether the next card can follow)
 *     RAISES (name)
 *
 * On a card are an L for a literal, a V for a variable, a C for something that has been captured, an N for a number, a P for a place,
 * an F for a subprogram, a G for what one captures, takes and leaves, an X for an exception, and an S for a text.
 *
 * On the stack, with the top first, N is a number, T is a truth, a and b are anything, r is a reference to an a, and f is a closure.
 * c stands for all that it captures, x for all that it takes, and y for all that it leaves. s is the closure whose cards are being done,
 * and z is all that it has to leave.
 *
 * Whoever includes this says before what CARD or RAISES is to be, and gets a line of that for each.
 */
#ifndef CARD
#define CARD(name, written, takes, leaves, follows)
#endif
#ifndef RAISES
#define RAISES(name)
#endif

CARD (LOAD_LITERAL,                   "L",  "",   "a",  1)
CARD (LOAD_VALUE,                     "V",  "",   "a",  1)
CARD (STORE_VALUE,                    "V",  "a",  "",   1)
CARD (POP_STACK,                      "",   "a",  "",   1)
CARD (SWAP,                           "",   "ab", "ba", 1)
CARD (ADD_INTEGER,                    "",   "NN", "N",  1)
CARD (SUBTRACT_INTEGER,               "",   "NN", "N",  1)
CARD (MULTIPLY_INTEGER,               "",   "NN", "N",  1)
CARD (DIVIDE_INTEGER,                 "",   "NN", "N",  1)
CARD (REM_INTEGER,                    "",   "NN", "N",  1)
CARD (MOD_INTEGER,                    "",   "NN", "N",  1)
CARD (NEGATE_INTEGER,                 "",   "N",  "N",  1)
CARD (ABS_INTEGER,                    "",   "N",  "N",  1)
CARD (EQUALS_INTEGER,                 "",   "NN", "T",  1)
CARD (NOT_EQUALS_INTEGER,             "",   "NN", "T",  1)
CARD (LESS_THAN_INTEGER,              "",   "NN", "T",  1)
CARD (GREATER_THAN_INTEGER,           "",   "NN", "T",  1)
CARD (LESS_THAN_OR_EQUALS_INTEGER,    "",   "NN", "T",  1)
CARD (GREATER_THAN_OR_EQUALS_INTEGER, "",   "NN", "T",  1)
CARD (AND,                            "",   "TT", "T",  1)
CARD (OR,                             "",   "TT", "T",  1)
CARD (XOR,                            "",   "TT", "T",  1)
CARD (NOT,                            "",   "T",  "T",  1)
CARD (CHECK_RANGE,                    "NN", "N",  "N",  1)
CARD (IN_INTEGER,                     "NN", "N",  "T",  1)
CARD (BRANCH,                         "P",  "",   "",   0)
CARD (BRANCH_IF_TRUE,                 "P",  "T",  "",   1)
CARD (BRANCH_IF_FALSE,                "P",  "T",  "",   1)
CARD (INCREMENT,                      "",   "N",  "N",  1)
CARD (DECREMENT,                      "",   "N",  "N",  1)
CARD (BRANCH_GREATER_THAN,            "P",  "NN", "NN", 1)
CARD (BRANCH_LESS_THAN,               "P",  "NN", "NN", 1)
CARD (RAISE,                          "X",  "",   "",   0)
CARD (SUBPROGRAM,                     "G",  "",   "",   0)
CARD (MAKE_CLOSURE,                   "F",  "c",  "f",  1)
CARD (LOAD_CAPTURED,                  "C",  "",   "a",  1)
CARD (LOAD_SELF,                      "",   "",   "s",  1)
CARD (CALL_CLOSURE,                   "",   "fx", "y",  1)
CARD (RETURN,                         "",   "z",  "",   0)
CARD (ALLOCATE_REFERENCE,             "",   "a",  "r",  1)
CARD (LOAD_INDIRECT_VALUE,            "",   "r",  "a",  1)
CARD (STORE_INDIRECT_VALUE,           "",   "ra", "",   1)
CARD (PUT_INTEGER,                    "",   "N",  "",   1)
CARD (PUT_TEXT,                       "S",  "",   "",   1)
CARD (NEW_LINE,                       "",   "",   "",   1)
CARD (TAP,                            "",   "N",  "",   1)
CARD (WAIT,                           "",   "N",  "",   1)
CARD (ACROSS,                         "",   "",   "N",  1)
CARD (HEIGHT,                         "",   "",   "N",  1)
CARD (COINS,                          "",   "",   "N",  1)
CARD (ASK,                            "N",  "",   "N",  1)
CARD (TELL,                           "N",  "N",  "",   1)

RAISES (CONSTRAINT_ERROR)
RAISES (PROGRAM_ERROR)
RAISES (STORAGE_ERROR)
RAISES (BURNT)

#undef CARD
#undef RAISES

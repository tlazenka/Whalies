/*
 * The texts of SlopBlaster, in English.
 *
 * hub sync writes this file from Localizable.xcstrings, at the top of the repository. A text is changed there. POTSLOP/STRINGS.md says how.
 *
 * Each is its number and the text, so a compiler can see whether a call has what the text needs. One that depends on a number has a form
 * for one, and one for any other number. -1 is the number of a name that is the same in every language.
 */
#ifndef SLOPBLASTER_LOCALIZABLE_H
#define SLOPBLASTER_LOCALIZABLE_H

enum {
    AT_COMMAND_AGAIN,
    AT_COMMAND_CALL,
    AT_COMMAND_EAST,
    AT_COMMAND_HELP,
    AT_COMMAND_INVENTORY,
    AT_COMMAND_LOOK,
    AT_COMMAND_MARK,
    AT_COMMAND_MARK_EAST,
    AT_COMMAND_MARK_WEST,
    AT_COMMAND_NORTH,
    AT_COMMAND_QUIT,
    AT_COMMAND_RESTART,
    AT_COMMAND_SOUTH,
    AT_COMMAND_STAND,
    AT_COMMAND_TAKE,
    AT_COMMAND_UNDO,
    AT_COMMAND_WAIT,
    AT_COMMAND_WEST,
    AT_SAYS_NOT_UNDERSTOOD,
    AT_SAYS_NOTHING_TO_UNDO,
    AT_SAYS_UNKNOWN_WORD,
    AT_TELLS_AT_EAST_BANK,
    AT_TELLS_AT_EAST_OF_ISLAND,
    AT_TELLS_AT_ISLAND,
    AT_TELLS_AT_NORTH_BANK,
    AT_TELLS_AT_NORTH_OF_ISLAND,
    AT_TELLS_AT_WEST_BANK,
    AT_TELLS_AT_WEST_OF_ISLAND,
    AT_TELLS_BEGINS,
    AT_TELLS_CARRIES_NOTHING,
    AT_TELLS_CARRIES_TOY,
    AT_TELLS_DRIFTS,
    AT_TELLS_EAST_IS_MARKED,
    AT_TELLS_GOES_IN,
    AT_TELLS_HAS_IT,
    AT_TELLS_IS_MARKED,
    AT_TELLS_MARKED,
    AT_TELLS_NO_ANSWER,
    AT_TELLS_NO_WAY,
    AT_TELLS_NOBODY_COMES,
    AT_TELLS_NOT_HERE,
    AT_TELLS_OVER,
    AT_TELLS_SHAKES,
    AT_TELLS_SHUT,
    AT_TELLS_STANDS_ON_TOY,
    AT_TELLS_TAKEN,
    AT_TELLS_TIME_PASSES,
    AT_TELLS_TOO_HIGH,
    AT_TELLS_TOY_BELOW,
    AT_TELLS_TOY_HERE,
    AT_TELLS_VISITOR_COMES,
    AT_TELLS_WEST_IS_MARKED,
    AT_TELLS_WHICH_PLANT,
    AT_WORDS_SKIPPED,
    TEXTS
};

#define TEXT_COMMAND_AGAIN AT_COMMAND_AGAIN, "again, g"
#define TEXT_COMMAND_CALL AT_COMMAND_CALL, "call, call at door"
#define TEXT_COMMAND_EAST AT_COMMAND_EAST, "east, e, go east, walk east, swim east, jump east"
#define TEXT_COMMAND_HELP AT_COMMAND_HELP, "help"
#define TEXT_COMMAND_INVENTORY AT_COMMAND_INVENTORY, "inventory, i"
#define TEXT_COMMAND_LOOK AT_COMMAND_LOOK, "look, l, look around"
#define TEXT_COMMAND_MARK AT_COMMAND_MARK, "mark plant, mark"
#define TEXT_COMMAND_MARK_EAST AT_COMMAND_MARK_EAST, "mark east plant, east plant, mark east"
#define TEXT_COMMAND_MARK_WEST AT_COMMAND_MARK_WEST, "mark west plant, west plant, mark west"
#define TEXT_COMMAND_NORTH AT_COMMAND_NORTH, "north, n, go north, walk north, swim north, jump north"
#define TEXT_COMMAND_QUIT AT_COMMAND_QUIT, "quit, q"
#define TEXT_COMMAND_RESTART AT_COMMAND_RESTART, "restart"
#define TEXT_COMMAND_SOUTH AT_COMMAND_SOUTH, "south, s, go south, walk south, swim south, jump south"
#define TEXT_COMMAND_STAND AT_COMMAND_STAND, "stand on toy, stand, climb toy, climb on toy, get on toy, step on toy, jump on toy"
#define TEXT_COMMAND_TAKE AT_COMMAND_TAKE, "take toy, take, get toy, pick up toy, pick toy up, fetch toy"
#define TEXT_COMMAND_UNDO AT_COMMAND_UNDO, "undo"
#define TEXT_COMMAND_WAIT AT_COMMAND_WAIT, "wait, z"
#define TEXT_COMMAND_WEST AT_COMMAND_WEST, "west, w, go west, walk west, swim west, jump west"
#define TEXT_SAYS_NOT_UNDERSTOOD AT_SAYS_NOT_UNDERSTOOD, "I don't understand that."
#define TEXT_SAYS_NOTHING_TO_UNDO AT_SAYS_NOTHING_TO_UNDO, "There is nothing to undo."
#define TEXT_SAYS_UNKNOWN_WORD AT_SAYS_UNKNOWN_WORD, "I don't know the word \"%s\"."
#define TEXT_TELLS_AT_EAST_BANK AT_TELLS_AT_EAST_BANK, "East Bank\nThere is water to the north, south and west."
#define TEXT_TELLS_AT_EAST_OF_ISLAND AT_TELLS_AT_EAST_OF_ISLAND, "East of Island\nThe water between the island, to the west, and a high bank, to the east."
#define TEXT_TELLS_AT_ISLAND AT_TELLS_AT_ISLAND, "Island\nThere is water to the north, east and west. There is a plant here."
#define TEXT_TELLS_AT_NORTH_BANK AT_TELLS_AT_NORTH_BANK, "North Bank\nTo the north is a door. There is a plant to the west of it, and a plant to the east. A path leads west. To the south is the water."
#define TEXT_TELLS_AT_NORTH_OF_ISLAND AT_TELLS_AT_NORTH_OF_ISLAND, "North of Island\nThe water between the island, to the south, and a high bank, to the north."
#define TEXT_TELLS_AT_WEST_BANK AT_TELLS_AT_WEST_BANK, "West Bank\nA path leads north. To the east is the water."
#define TEXT_TELLS_AT_WEST_OF_ISLAND AT_TELLS_AT_WEST_OF_ISLAND, "West of Island\nThe water between the island, to the east, and a high bank, to the west."
#define TEXT_TELLS_BEGINS AT_TELLS_BEGINS, "You are Whaley, on an island in a pond, with a toy on your back. To the north, across the water, is a door."
#define TEXT_TELLS_CARRIES_NOTHING AT_TELLS_CARRIES_NOTHING, "You are carrying nothing."
#define TEXT_TELLS_CARRIES_TOY AT_TELLS_CARRIES_TOY, "You are carrying a toy."
#define TEXT_TELLS_DRIFTS AT_TELLS_DRIFTS, "It drifts to the foot of the west bank."
#define TEXT_TELLS_EAST_IS_MARKED AT_TELLS_EAST_IS_MARKED, "The east plant is marked."
#define TEXT_TELLS_GOES_IN AT_TELLS_GOES_IN, "You call. The door opens, and you go in."
#define TEXT_TELLS_HAS_IT AT_TELLS_HAS_IT, "You have it already."
#define TEXT_TELLS_IS_MARKED AT_TELLS_IS_MARKED, "The plant is marked."
#define TEXT_TELLS_MARKED AT_TELLS_MARKED, "Marked."
#define TEXT_TELLS_NO_ANSWER AT_TELLS_NO_ANSWER, "You call. Nothing happens."
#define TEXT_TELLS_NO_WAY AT_TELLS_NO_WAY, "You can't go that way."
#define TEXT_TELLS_NOBODY_COMES AT_TELLS_NOBODY_COMES, "Nobody comes after you."
#define TEXT_TELLS_NOT_HERE AT_TELLS_NOT_HERE, "It is not here."
#define TEXT_TELLS_OVER AT_TELLS_OVER, "The game is over."
#define TEXT_TELLS_SHAKES AT_TELLS_SHAKES, "You shake yourself. The toy flies off your back, into the water."
#define TEXT_TELLS_SHUT AT_TELLS_SHUT, "The door is shut."
#define TEXT_TELLS_STANDS_ON_TOY AT_TELLS_STANDS_ON_TOY, "You are standing on the toy."
#define TEXT_TELLS_TAKEN AT_TELLS_TAKEN, "Taken."
#define TEXT_TELLS_TIME_PASSES AT_TELLS_TIME_PASSES, "Time passes."
#define TEXT_TELLS_TOO_HIGH AT_TELLS_TOO_HIGH, "The bank is too high."
#define TEXT_TELLS_TOY_BELOW AT_TELLS_TOY_BELOW, "The toy is in the water, at the foot of the bank."
#define TEXT_TELLS_TOY_HERE AT_TELLS_TOY_HERE, "The toy is here."
#define TEXT_TELLS_VISITOR_COMES AT_TELLS_VISITOR_COMES, "A visitor comes across the water after you, and calls at the door."
#define TEXT_TELLS_WEST_IS_MARKED AT_TELLS_WEST_IS_MARKED, "The west plant is marked."
#define TEXT_TELLS_WHICH_PLANT AT_TELLS_WHICH_PLANT, "Which plant, the west plant or the east plant?"
#define TEXT_WORDS_SKIPPED AT_WORDS_SKIPPED, "the, a, an, at, to"

#endif

/*
 * Trial -- its tables, its world as it begins, and its machines (see trial.h).
 *
 * SlopBlaster's schema wrote this from tests/trial/Trial.scala.  To change it, change that, and run
 * "make gen".
 */
#include "trial.h"

/* ---- the tables, and where a world has their rows ---- */

static const slop_column trial_air_columns[] = {
	{ "x", offsetof(trial_air, x), NULL, 0 },
	{ "y", offsetof(trial_air, y), NULL, 0 }
};

static const slop_column trial_wall_columns[] = {
	{ "x", offsetof(trial_wall, x), NULL, 0 },
	{ "y", offsetof(trial_wall, y), NULL, 0 }
};

static const char *const trial_food_states[] = { "adrift", "eaten" };
static const slop_column trial_food_columns[] = {
	{ "state", offsetof(trial_food, state), trial_food_states, 2 },
	{ "x", offsetof(trial_food, x), NULL, 0 },
	{ "y", offsetof(trial_food, y), NULL, 0 }
};

static const char *const trial_goal_states[] = { "waiting", "reached" };
static const slop_column trial_goal_columns[] = {
	{ "state", offsetof(trial_goal, state), trial_goal_states, 2 },
	{ "x", offsetof(trial_goal, x), NULL, 0 },
	{ "y", offsetof(trial_goal, y), NULL, 0 }
};

static const char *const trial_thorn_states[] = { "rising", "sinking" };
static const slop_column trial_thorn_columns[] = {
	{ "state", offsetof(trial_thorn, state), trial_thorn_states, 2 },
	{ "x", offsetof(trial_thorn, x), NULL, 0 },
	{ "y", offsetof(trial_thorn, y), NULL, 0 },
	{ "next", offsetof(trial_thorn, next), NULL, 0 }
};

static const char *const trial_trap_states[] = { "resting", "snapping", "nipping", "gone" };
static const slop_column trial_trap_columns[] = {
	{ "state", offsetof(trial_trap, state), trial_trap_states, 4 },
	{ "x", offsetof(trial_trap, x), NULL, 0 },
	{ "y", offsetof(trial_trap, y), NULL, 0 },
	{ "next", offsetof(trial_trap, next), NULL, 0 }
};

static const char *const trial_swimmer_states[] = { "swimming", "stung", "drowned", "home" };
static const slop_column trial_swimmer_columns[] = {
	{ "state", offsetof(trial_swimmer, state), trial_swimmer_states, 4 },
	{ "x", offsetof(trial_swimmer, x), NULL, 0 },
	{ "y", offsetof(trial_swimmer, y), NULL, 0 },
	{ "air", offsetof(trial_swimmer, air), NULL, 0 },
	{ "sink", offsetof(trial_swimmer, sink), NULL, 0 },
	{ "eaten", offsetof(trial_swimmer, eaten), NULL, 0 }
};

static const slop_column trial_box_columns[] = {
	{ "x", offsetof(slop_box, x), NULL, 0 },
	{ "y", offsetof(slop_box, y), NULL, 0 },
	{ "w", offsetof(slop_box, w), NULL, 0 },
	{ "h", offsetof(slop_box, h), NULL, 0 }
};

static const slop_table trial_tables[] = {
	{ "air", sizeof(trial_air), offsetof(trial_world, air), offsetof(trial_world, nair), offsetof(trial_world, air_changed),
	  2, trial_air_columns, 0, 1, -1, "~", 0, -1, -1, -1 },
	{ "wall", sizeof(trial_wall), offsetof(trial_world, wall), offsetof(trial_world, nwall), offsetof(trial_world, wall_changed),
	  2, trial_wall_columns, 0, 1, -1, "#", 0, -1, -1, -1 },
	{ "food", sizeof(trial_food), offsetof(trial_world, food), offsetof(trial_world, nfood), offsetof(trial_world, food_changed),
	  3, trial_food_columns, 1, 2, 0, "* ", 0, TRIAL_BOX_FOOD_BODY, -1, TRIAL_BOX_FOOD_HURT },
	{ "goal", sizeof(trial_goal), offsetof(trial_world, goal), offsetof(trial_world, ngoal), offsetof(trial_world, goal_changed),
	  3, trial_goal_columns, 1, 2, 0, "GG", 0, TRIAL_BOX_GOAL_BODY, -1, TRIAL_BOX_GOAL_HURT },
	{ "thorn", sizeof(trial_thorn), offsetof(trial_world, thorn), offsetof(trial_world, nthorn), offsetof(trial_world, thorn_changed),
	  4, trial_thorn_columns, 1, 2, 0, "tt", 0, TRIAL_BOX_THORN_BODY, TRIAL_BOX_THORN_HIT, -1 },
	{ "trap", sizeof(trial_trap), offsetof(trial_world, trap), offsetof(trial_world, ntrap), offsetof(trial_world, trap_changed),
	  4, trial_trap_columns, 1, 2, 0, "wWW ", 0, TRIAL_BOX_TRAP_BODY, TRIAL_BOX_TRAP_HIT, TRIAL_BOX_TRAP_HURT },
	{ "swimmer", sizeof(trial_swimmer), offsetof(trial_world, swimmer), offsetof(trial_world, nswimmer), offsetof(trial_world, swimmer_changed),
	  6, trial_swimmer_columns, 1, 2, 0, "sxxs", 0, TRIAL_BOX_SWIMMER_BODY, TRIAL_BOX_SWIMMER_HIT, TRIAL_BOX_SWIMMER_HURT },
	{ "box", sizeof(slop_box), offsetof(trial_world, box), offsetof(trial_world, nbox), offsetof(trial_world, box_changed),
	  4, trial_box_columns, -1, -1, -1, NULL, TRIAL_BOXES, -1, -1, -1 }
};

static const slop_tunable trial_tunables[] = {
	{ "sink_every", offsetof(trial_world, tune.sink_every) },
	{ "breath", offsetof(trial_world, tune.breath) },
	{ "drift_every", offsetof(trial_world, tune.drift_every) },
	{ "hunger", offsetof(trial_world, tune.hunger) },
	{ "snap_every", offsetof(trial_world, tune.snap_every) },
	{ "fright", offsetof(trial_world, tune.fright) },
	{ "ease", offsetof(trial_world, tune.ease) },
	{ "calm", offsetof(trial_world, tune.calm) }
};

/* ---- the lines of the log, the keys, and how it can end ---- */

static const slop_kind trial_kinds[] = {
	{ "tick", SLOP_CLOCK, "" },
	{ "left", SLOP_INPUT, "" },
	{ "right", SLOP_INPUT, "" },
	{ "up", SLOP_INPUT, "" },
	{ "down", SLOP_INPUT, "" },
	{ "sting", SLOP_GAME, "" },
	{ "bite", SLOP_GAME, "" },
	{ "ate", SLOP_GAME, "" },
	{ "welcome", SLOP_GAME, "" },
	{ "reunite", SLOP_GAME, "" },
	{ "nip", SLOP_GAME, "" },
	{ "nipped", SLOP_GAME, "" },
	{ "chase", SLOP_GAME, "" },
	{ "food.adrift", SLOP_STATE, "" },
	{ "food.eaten", SLOP_STATE, "Food # is eaten." },
	{ "goal.waiting", SLOP_STATE, "" },
	{ "goal.reached", SLOP_STATE, "The goal is reached." },
	{ "thorn.rising", SLOP_STATE, "" },
	{ "thorn.sinking", SLOP_STATE, "" },
	{ "trap.resting", SLOP_STATE, "" },
	{ "trap.snapping", SLOP_STATE, "" },
	{ "trap.nipping", SLOP_STATE, "A trap nips the swimmer." },
	{ "trap.gone", SLOP_STATE, "A trap is gone." },
	{ "swimmer.swimming", SLOP_STATE, "" },
	{ "swimmer.stung", SLOP_STATE, "A thorn stings the swimmer." },
	{ "swimmer.drowned", SLOP_STATE, "The swimmer has no air left." },
	{ "swimmer.home", SLOP_STATE, "The swimmer is at the goal." },
	{ "air:x", SLOP_CHANGE, "The x of air # is $ now, and was %." },
	{ "air:y", SLOP_CHANGE, "The y of air # is $ now, and was %." },
	{ "air+", SLOP_CHANGE, "There is a new air, #." },
	{ "air-", SLOP_CHANGE, "Air # is gone." },
	{ "wall:x", SLOP_CHANGE, "The x of wall # is $ now, and was %." },
	{ "wall:y", SLOP_CHANGE, "The y of wall # is $ now, and was %." },
	{ "wall+", SLOP_CHANGE, "There is a new wall, #." },
	{ "wall-", SLOP_CHANGE, "Wall # is gone." },
	{ "food:x", SLOP_CHANGE, "The x of food # is $ now, and was %." },
	{ "food:y", SLOP_CHANGE, "The y of food # is $ now, and was %." },
	{ "food+", SLOP_CHANGE, "There is a new food, #." },
	{ "food-", SLOP_CHANGE, "Food # is gone." },
	{ "goal:x", SLOP_CHANGE, "The x of goal # is $ now, and was %." },
	{ "goal:y", SLOP_CHANGE, "The y of goal # is $ now, and was %." },
	{ "goal+", SLOP_CHANGE, "There is a new goal, #." },
	{ "goal-", SLOP_CHANGE, "Goal # is gone." },
	{ "thorn:x", SLOP_CHANGE, "The x of thorn # is $ now, and was %." },
	{ "thorn:y", SLOP_CHANGE, "The y of thorn # is $ now, and was %." },
	{ "thorn:next", SLOP_CHANGE, "The next of thorn # is $ now, and was %." },
	{ "thorn+", SLOP_CHANGE, "There is a new thorn, #." },
	{ "thorn-", SLOP_CHANGE, "Thorn # is gone." },
	{ "trap:x", SLOP_CHANGE, "The x of trap # is $ now, and was %." },
	{ "trap:y", SLOP_CHANGE, "The y of trap # is $ now, and was %." },
	{ "trap:next", SLOP_CHANGE, "The next of trap # is $ now, and was %." },
	{ "trap+", SLOP_CHANGE, "There is a new trap, #." },
	{ "trap-", SLOP_CHANGE, "Trap # is gone." },
	{ "swimmer:x", SLOP_CHANGE, "The x of swimmer # is $ now, and was %." },
	{ "swimmer:y", SLOP_CHANGE, "The y of swimmer # is $ now, and was %." },
	{ "swimmer:air", SLOP_CHANGE, "The air of swimmer # is $ now, and was %." },
	{ "swimmer:sink", SLOP_CHANGE, "The sink of swimmer # is $ now, and was %." },
	{ "swimmer:eaten", SLOP_CHANGE, "The eaten of swimmer # is $ now, and was %." },
	{ "swimmer+", SLOP_CHANGE, "There is a new swimmer, #." },
	{ "swimmer-", SLOP_CHANGE, "Swimmer # is gone." },
	{ "tune:sink_every", SLOP_CHANGE, "sink_every is $ now, and was %." },
	{ "tune:breath", SLOP_CHANGE, "breath is $ now, and was %." },
	{ "tune:drift_every", SLOP_CHANGE, "drift_every is $ now, and was %." },
	{ "tune:hunger", SLOP_CHANGE, "hunger is $ now, and was %." },
	{ "tune:snap_every", SLOP_CHANGE, "snap_every is $ now, and was %." },
	{ "tune:fright", SLOP_CHANGE, "fright is $ now, and was %." },
	{ "tune:ease", SLOP_CHANGE, "ease is $ now, and was %." },
	{ "tune:calm", SLOP_CHANGE, "calm is $ now, and was %." },
	{ "box:x", SLOP_CHANGE, "The x of box # is $ now, and was %." },
	{ "box:y", SLOP_CHANGE, "The y of box # is $ now, and was %." },
	{ "box:w", SLOP_CHANGE, "The w of box # is $ now, and was %." },
	{ "box:h", SLOP_CHANGE, "The h of box # is $ now, and was %." },
	{ "adjust:breath", SLOP_DIFFICULTY, "A swimmer has more air for each time that the game was gone back to: the game adds $ to breath now, and added % before." },
	{ "adjust:fright", SLOP_DIFFICULTY, "A nip costs a swimmer less for each nip of the last minute: the game adds $ to fright now, and added % before." }
};

static const slop_key trial_keys[] = {
	{ "left", TRIAL_LEFT },
	{ "a", TRIAL_LEFT },
	{ "h", TRIAL_LEFT },
	{ "right", TRIAL_RIGHT },
	{ "d", TRIAL_RIGHT },
	{ "l", TRIAL_RIGHT },
	{ "up", TRIAL_UP },
	{ "w", TRIAL_UP },
	{ "k", TRIAL_UP },
	{ "down", TRIAL_DOWN },
	{ "s", TRIAL_DOWN },
	{ "j", TRIAL_DOWN }
};

static const slop_outcome trial_outcomes[] = {
	{ "won", "The swimmer is at the goal." },
	{ "lost", "The swimmer is gone." }
};

/* ---- trial.sql, a statement each ---- */

static const char *const trial_sql[] = {
	"-- Trial: A swimmer has to eat, to breathe, and to get to the goal.\n"
	"--\n"
	"-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from\n"
	"-- tests/trial/Trial.scala: to change it, change that, and run \"make gen\". It takes SQLite 3.25 or later.",
	"-- What this file is: of which game, of which version of it, and how many ticks have been played\n"
	"CREATE TABLE meta (\n"
	"\tkey TEXT PRIMARY KEY,\n"
	"\tvalue TEXT NOT NULL\n"
	") WITHOUT ROWID;",
	"-- What can be tuned. The game takes up a change of a value while it runs, and writes it into the log.\n"
	"CREATE TABLE tunable (\n"
	"\tname TEXT PRIMARY KEY,\n"
	"\tvalue INTEGER NOT NULL CHECK (typeof(value) = 'integer'),\n"
	"\tsays TEXT NOT NULL\n"
	") WITHOUT ROWID;",
	"INSERT INTO tunable (name, value, says) VALUES\n"
	"\t('sink_every', 12, 'ticks until a swimmer that does nothing is one cell deeper'),\n"
	"\t('breath', 600, 'ticks that a swimmer can stay away from the air'),\n"
	"\t('drift_every', 8, 'ticks from one cell of a thorn''s way to the next'),\n"
	"\t('hunger', 5, 'food that a swimmer has to eat before it can get to the goal'),\n"
	"\t('snap_every', 100, 'ticks that a trap snaps for, and then rests for'),\n"
	"\t('fright', 200, 'ticks of air that a nip costs a swimmer'),\n"
	"\t('ease', 100, 'ticks of air more that a swimmer has for each time that the game was gone back to'),\n"
	"\t('calm', 50, 'ticks of air less that a nip costs for each nip of the last minute');",
	"-- What can be tuned is what the game knows: a value can be changed, and nothing else about them\n"
	"CREATE TRIGGER tunable_stays BEFORE UPDATE OF name ON tunable\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'what can be tuned keeps its name: its value is what can be changed');\n"
	"END;",
	"CREATE TRIGGER tunable_no_more BEFORE INSERT ON tunable\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'what can be tuned is what the game knows: there is no making more of it');\n"
	"END;",
	"CREATE TRIGGER tunable_no_less BEFORE DELETE ON tunable\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'what can be tuned is what the game knows: there is no taking any of it away');\n"
	"END;",
	"-- A cell at the surface, where a swimmer can breathe\n"
	"CREATE TABLE air (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO air (id, x, y) VALUES\n"
	"\t(1, 1, 0),\n"
	"\t(2, 2, 0),\n"
	"\t(3, 3, 0),\n"
	"\t(4, 4, 0),\n"
	"\t(5, 5, 0),\n"
	"\t(6, 6, 0),\n"
	"\t(7, 7, 0),\n"
	"\t(8, 8, 0),\n"
	"\t(9, 9, 0),\n"
	"\t(10, 10, 0),\n"
	"\t(11, 11, 0),\n"
	"\t(12, 12, 0),\n"
	"\t(13, 13, 0),\n"
	"\t(14, 14, 0),\n"
	"\t(15, 15, 0),\n"
	"\t(16, 16, 0),\n"
	"\t(17, 17, 0),\n"
	"\t(18, 18, 0),\n"
	"\t(19, 19, 0),\n"
	"\t(20, 20, 0),\n"
	"\t(21, 21, 0),\n"
	"\t(22, 22, 0);",
	"-- A cell of rock, which nothing gets through\n"
	"CREATE TABLE wall (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO wall (id, x, y) VALUES\n"
	"\t(1, 0, 0),\n"
	"\t(2, 23, 0),\n"
	"\t(3, 0, 1),\n"
	"\t(4, 19, 1),\n"
	"\t(5, 20, 1),\n"
	"\t(6, 21, 1),\n"
	"\t(7, 22, 1),\n"
	"\t(8, 23, 1),\n"
	"\t(9, 0, 2),\n"
	"\t(10, 8, 2),\n"
	"\t(11, 9, 2),\n"
	"\t(12, 10, 2),\n"
	"\t(13, 11, 2),\n"
	"\t(14, 20, 2),\n"
	"\t(15, 21, 2),\n"
	"\t(16, 22, 2),\n"
	"\t(17, 23, 2),\n"
	"\t(18, 0, 3),\n"
	"\t(19, 1, 3),\n"
	"\t(20, 2, 3),\n"
	"\t(21, 3, 3),\n"
	"\t(22, 11, 3),\n"
	"\t(23, 15, 3),\n"
	"\t(24, 16, 3),\n"
	"\t(25, 17, 3),\n"
	"\t(26, 18, 3),\n"
	"\t(27, 19, 3),\n"
	"\t(28, 20, 3),\n"
	"\t(29, 21, 3),\n"
	"\t(30, 22, 3),\n"
	"\t(31, 23, 3),\n"
	"\t(32, 0, 4);",
	"INSERT INTO wall (id, x, y) VALUES\n"
	"\t(33, 11, 4),\n"
	"\t(34, 23, 4),\n"
	"\t(35, 0, 5),\n"
	"\t(36, 11, 5),\n"
	"\t(37, 23, 5),\n"
	"\t(38, 0, 6),\n"
	"\t(39, 5, 6),\n"
	"\t(40, 6, 6),\n"
	"\t(41, 7, 6),\n"
	"\t(42, 8, 6),\n"
	"\t(43, 9, 6),\n"
	"\t(44, 10, 6),\n"
	"\t(45, 11, 6),\n"
	"\t(46, 23, 6),\n"
	"\t(47, 0, 7),\n"
	"\t(48, 18, 7),\n"
	"\t(49, 23, 7),\n"
	"\t(50, 0, 8),\n"
	"\t(51, 18, 8),\n"
	"\t(52, 23, 8),\n"
	"\t(53, 0, 9),\n"
	"\t(54, 7, 9),\n"
	"\t(55, 8, 9),\n"
	"\t(56, 9, 9),\n"
	"\t(57, 10, 9),\n"
	"\t(58, 18, 9),\n"
	"\t(59, 23, 9),\n"
	"\t(60, 0, 10),\n"
	"\t(61, 10, 10),\n"
	"\t(62, 23, 10),\n"
	"\t(63, 0, 11),\n"
	"\t(64, 1, 11);",
	"INSERT INTO wall (id, x, y) VALUES\n"
	"\t(65, 2, 11),\n"
	"\t(66, 3, 11),\n"
	"\t(67, 4, 11),\n"
	"\t(68, 5, 11),\n"
	"\t(69, 6, 11),\n"
	"\t(70, 7, 11),\n"
	"\t(71, 8, 11),\n"
	"\t(72, 9, 11),\n"
	"\t(73, 10, 11),\n"
	"\t(74, 11, 11),\n"
	"\t(75, 12, 11),\n"
	"\t(76, 13, 11),\n"
	"\t(77, 14, 11),\n"
	"\t(78, 15, 11),\n"
	"\t(79, 16, 11),\n"
	"\t(80, 17, 11),\n"
	"\t(81, 18, 11),\n"
	"\t(82, 19, 11),\n"
	"\t(83, 20, 11),\n"
	"\t(84, 21, 11),\n"
	"\t(85, 22, 11),\n"
	"\t(86, 23, 11);",
	"-- Something to eat\n"
	"CREATE TABLE food (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'adrift' CHECK (state IN ('adrift', 'eaten')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO food (id, state, x, y) VALUES\n"
	"\t(1, 'adrift', 19, 2),\n"
	"\t(2, 'adrift', 3, 4),\n"
	"\t(3, 'adrift', 3, 8),\n"
	"\t(4, 'adrift', 20, 8),\n"
	"\t(5, 'adrift', 14, 10);",
	"-- Where the swimmer has to get to, once it has eaten\n"
	"CREATE TABLE goal (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'waiting' CHECK (state IN ('waiting', 'reached')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO goal (id, state, x, y) VALUES\n"
	"\t(1, 'waiting', 3, 10);",
	"-- A thorn, which goes up and down, and stings\n"
	"CREATE TABLE thorn (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'rising' CHECK (state IN ('rising', 'sinking')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tnext INTEGER NOT NULL DEFAULT 0 CHECK (typeof(next) = 'integer') -- the tick of its next move\n"
	");",
	"INSERT INTO thorn (id, state, x, y, next) VALUES\n"
	"\t(1, 'rising', 7, 5, 0),\n"
	"\t(2, 'rising', 16, 5, 0),\n"
	"\t(3, 'sinking', 13, 8, 0);",
	"-- A trap on its ledge, which snaps for a while, and then rests\n"
	"CREATE TABLE trap (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'resting' CHECK (state IN ('resting', 'snapping', 'nipping', 'gone')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tnext INTEGER NOT NULL DEFAULT 100 CHECK (typeof(next) = 'integer') -- the tick in which it begins to rest, or to snap again\n"
	");",
	"INSERT INTO trap (id, state, x, y, next) VALUES\n"
	"\t(1, 'snapping', 18, 2, 100);",
	"-- The swimmer that somebody plays\n"
	"CREATE TABLE swimmer (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'swimming' CHECK (state IN ('swimming', 'stung', 'drowned', 'home')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tair INTEGER NOT NULL DEFAULT 0 CHECK (typeof(air) = 'integer'), -- the tick of its last breath\n"
	"\tsink INTEGER NOT NULL DEFAULT 12 CHECK (typeof(sink) = 'integer'), -- the tick in which it sinks by a cell, if nobody does anything\n"
	"\teaten INTEGER NOT NULL DEFAULT 0 CHECK (typeof(eaten) = 'integer' AND eaten >= 0) -- so much food it has eaten\n"
	");",
	"INSERT INTO swimmer (id, state, x, y, air, sink, eaten) VALUES\n"
	"\t(1, 'swimming', 3, 1, 0, 12, 0);",
	"-- What is seen of a row, where it hits, and where it can be hurt: boxes, in parts of a cell, of which a cell has 16,\n"
	"-- from the upper left corner of the cell that the row is in. A box that is not wide or not high is none. The game takes\n"
	"-- up a change of x, y, w or h while it runs, and writes it into the log.\n"
	"CREATE TABLE box (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tcomponent TEXT NOT NULL, -- whose it is\n"
	"\tstate TEXT NOT NULL, -- in which of its states; empty for all of them\n"
	"\tkind TEXT NOT NULL CHECK (kind IN ('body', 'hit', 'hurt')), -- what is seen, where it hits, where it can be hurt\n"
	"\tside TEXT NOT NULL CHECK (side IN ('player', 'enemy', 'hazard', 'target')), -- on which side its rows are\n"
	"\tx INTEGER NOT NULL CHECK (typeof(x) = 'integer'),\n"
	"\ty INTEGER NOT NULL CHECK (typeof(y) = 'integer'),\n"
	"\tw INTEGER NOT NULL CHECK (typeof(w) = 'integer' AND w >= 0),\n"
	"\th INTEGER NOT NULL CHECK (typeof(h) = 'integer' AND h >= 0),\n"
	"\tUNIQUE (component, state, kind)\n"
	");",
	"INSERT INTO box (id, component, state, kind, side, x, y, w, h) VALUES\n"
	"\t(1, 'food', '', 'body', 'target', 0, 0, 16, 16),\n"
	"\t(2, 'food', 'adrift', 'hurt', 'target', 0, 0, 16, 16),\n"
	"\t(3, 'food', 'eaten', 'hurt', 'target', 0, 0, 0, 0),\n"
	"\t(4, 'goal', '', 'body', 'target', 0, 0, 16, 16),\n"
	"\t(5, 'goal', 'waiting', 'hurt', 'target', 0, 0, 16, 16),\n"
	"\t(6, 'goal', 'reached', 'hurt', 'target', 0, 0, 0, 0),\n"
	"\t(7, 'thorn', '', 'body', 'hazard', 0, 0, 16, 16),\n"
	"\t(8, 'thorn', 'rising', 'hit', 'hazard', 4, 4, 8, 8),\n"
	"\t(9, 'thorn', 'sinking', 'hit', 'hazard', 4, 4, 8, 8),\n"
	"\t(10, 'trap', '', 'body', 'enemy', 0, 0, 16, 16),\n"
	"\t(11, 'trap', 'resting', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(12, 'trap', 'snapping', 'hit', 'enemy', 4, 4, 8, 8),\n"
	"\t(13, 'trap', 'nipping', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(14, 'trap', 'gone', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(15, 'trap', 'resting', 'hurt', 'enemy', -4, 0, 24, 16),\n"
	"\t(16, 'trap', 'snapping', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(17, 'trap', 'nipping', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(18, 'trap', 'gone', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(19, 'swimmer', '', 'body', 'player', 0, 0, 16, 16),\n"
	"\t(20, 'swimmer', 'swimming', 'hit', 'player', 0, 0, 16, 16),\n"
	"\t(21, 'swimmer', 'stung', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(22, 'swimmer', 'drowned', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(23, 'swimmer', 'home', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(24, 'swimmer', 'swimming', 'hurt', 'player', 6, 6, 4, 4),\n"
	"\t(25, 'swimmer', 'stung', 'hurt', 'player', 0, 0, 0, 0),\n"
	"\t(26, 'swimmer', 'drowned', 'hurt', 'player', 0, 0, 0, 0),\n"
	"\t(27, 'swimmer', 'home', 'hurt', 'player', 0, 0, 0, 0);",
	"-- The boxes are those that the game knows: one can be moved, and made larger or smaller, and nothing else\n"
	"CREATE TRIGGER box_stays BEFORE UPDATE OF id, component, state, kind, side ON box\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'a box stays whose it is: its x, y, w and h are what can be changed');\n"
	"END;",
	"CREATE TRIGGER box_no_more BEFORE INSERT ON box\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'the boxes are those that the game knows: there is no making another');\n"
	"END;",
	"CREATE TRIGGER box_no_less BEFORE DELETE ON box\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'the boxes are those that the game knows: one that is to be none is made 0 wide');\n"
	"END;",
	"-- Boxes that are not generous to whoever plays. This has to be empty, and the file sees to it that it stays so. Where\n"
	"-- the player can be hurt, and where what is against the player hits, lies inside what is seen, with 2 to spare on every\n"
	"-- side, and is small: no more than one part in 4 of what is seen, across and down, where the player can be hurt, and\n"
	"-- one part in 2 where the others hit. Where the player hits, and where the others can be hurt, covers what is seen.\n"
	"CREATE VIEW ungenerous AS\n"
	"SELECT box.id, box.component, box.state, box.kind\n"
	"FROM box JOIN box AS body ON body.component = box.component AND body.kind = 'body'\n"
	"WHERE box.kind <> 'body' AND box.w > 0 AND box.h > 0 AND CASE\n"
	"\tWHEN box.side = 'player' AND box.kind = 'hurt' THEN\n"
	"\t\tbox.x < body.x + 2 OR box.y < body.y + 2 OR box.x + box.w > body.x + body.w - 2 OR box.y + box.h > body.y + body.h - 2\n"
	"\t\tOR box.w * 4 > body.w OR box.h * 4 > body.h\n"
	"\tWHEN box.side <> 'player' AND box.kind = 'hit' THEN\n"
	"\t\tbox.x < body.x + 2 OR box.y < body.y + 2 OR box.x + box.w > body.x + body.w - 2 OR box.y + box.h > body.y + body.h - 2\n"
	"\t\tOR box.w * 2 > body.w OR box.h * 2 > body.h\n"
	"\tELSE\n"
	"\t\tbox.x > body.x OR box.y > body.y OR box.x + box.w < body.x + body.w OR box.y + box.h < body.y + body.h\n"
	"\tEND;",
	"CREATE TRIGGER box_generous AFTER UPDATE OF x, y, w, h ON box\n"
	"WHEN EXISTS (SELECT 1 FROM ungenerous WHERE component = NEW.component)\n"
	"BEGIN\n"
	"\tSELECT RAISE(ABORT, 'a box has to stay generous: inside what is seen, with 2 to spare, and no more than one part in 4 of it each way where the player can be hurt, or one in 2 where others hit; and around what is seen where the player hits and where others can be hurt');\n"
	"END;",
	"-- Who hits whom: the rules of the game about a hit, in their order, each with the kind of row that hits and the kind\n"
	"-- that is hurt.\n"
	"CREATE VIEW hit_rule (id, name, hitter, hurt, says) AS\n"
	"VALUES\n"
	"\t(1, 'sting', 'thorn', 'swimmer', 'A thorn gets to a swimmer.'),\n"
	"\t(2, 'eat', 'swimmer', 'food', 'A swimmer gets to food.'),\n"
	"\t(3, 'welcome', 'swimmer', 'goal', 'A swimmer that has eaten enough gets to the goal.'),\n"
	"\t(4, 'nip', 'trap', 'swimmer', 'A trap gets to a swimmer.'),\n"
	"\t(5, 'chase', 'swimmer', 'trap', 'A swimmer gets to a trap.');",
	"-- How near two rows have to be for a hit to count: for every rule about a hit, every state of the row that hits and\n"
	"-- every state of the row that is hurt in which both have a box. It counts when the row that is hurt is less than\n"
	"-- from_left parts to the left of the row that hits, less than from_above above it, and so on, each counted from where\n"
	"-- the one row is to where the other is. seen_left and the others say the same of what is seen of the two, which is\n"
	"-- where they are seen to meet.\n"
	"CREATE VIEW near AS\n"
	"SELECT hit_rule.id AS id, hit.id AS hit_box, hurt.id AS hurt_box, hit_rule.name AS rule,\n"
	"\thit.component AS hitter, hit.state AS hitter_state, hurt.component AS hurt, hurt.state AS hurt_state,\n"
	"\thit.w AS hit_w, hit.h AS hit_h, mine.w AS hitter_w, mine.h AS hitter_h,\n"
	"\thurt.w AS hurt_w, hurt.h AS hurt_h, theirs.w AS seen_w, theirs.h AS seen_h,\n"
	"\thurt.x + hurt.w - hit.x AS from_left, hurt.y + hurt.h - hit.y AS from_above,\n"
	"\thit.x + hit.w - hurt.x AS from_right, hit.y + hit.h - hurt.y AS from_below,\n"
	"\ttheirs.x + theirs.w - mine.x AS seen_left, theirs.y + theirs.h - mine.y AS seen_above,\n"
	"\tmine.x + mine.w - theirs.x AS seen_right, mine.y + mine.h - theirs.y AS seen_below\n"
	"FROM hit_rule\n"
	"JOIN box AS hit ON hit.component = hit_rule.hitter AND hit.kind = 'hit' AND hit.w > 0 AND hit.h > 0\n"
	"JOIN box AS hurt ON hurt.component = hit_rule.hurt AND hurt.kind = 'hurt' AND hurt.w > 0 AND hurt.h > 0\n"
	"JOIN box AS mine ON mine.component = hit_rule.hitter AND mine.kind = 'body'\n"
	"JOIN box AS theirs ON theirs.component = hit_rule.hurt AND theirs.kind = 'body';",
	"-- What the boxes come to when the game runs. A row is in a cell, and a cell has 16 parts, so a hit counts as far as\n"
	"-- cells_left cells to the left of the row that hits, cells_above above it, and so on, which is cells of them in all.\n"
	"-- says is all of it as a sentence. It follows the boxes as they are, so it says what a change of one comes to.\n"
	"CREATE VIEW meeting AS\n"
	"SELECT id, hit_box, hurt_box, rule, hitter, hitter_state, hurt, hurt_state,\n"
	"\tfrom_left, from_above, from_right, from_below, seen_left, seen_above, seen_right, seen_below,\n"
	"\tcells_left, cells_above, cells_right, cells_below,\n"
	"\tmax(0, cells_left + cells_right + 1) * max(0, cells_above + cells_below + 1) AS cells,\n"
	"\trule || ', ' || hitter || CASE WHEN hitter_state = '' THEN '' ELSE ' ' || hitter_state END\n"
	"\t\t|| ' and ' || hurt || CASE WHEN hurt_state = '' THEN '' ELSE ' ' || hurt_state END\n"
	"\t\t|| ': the ' || hitter || ' hits in ' || hit_w || ' x ' || hit_h || ' of the ' || hitter_w || ' x ' || hitter_h\n"
	"\t\t|| ' that is seen of it, and the ' || hurt || ' can be hurt in ' || hurt_w || ' x ' || hurt_h || ' of ' || seen_w || ' x ' || seen_h\n"
	"\t\t|| '. It counts when the ' || hurt || ' is nearer than ' || from_left || ' parts to the left of the ' || hitter || ', '\n"
	"\t\t|| from_above || ' above, ' || from_right || ' to the right and ' || from_below || ' below, where what is seen of them meets at '\n"
	"\t\t|| seen_left || ', ' || seen_above || ', ' || seen_right || ' and ' || seen_below || '. '\n"
	"\t\t|| CASE\n"
	"\t\t\tWHEN cells_left + cells_right < 0 OR cells_above + cells_below < 0 THEN 'On the grid it never counts.'\n"
	"\t\t\tWHEN cells_left = 0 AND cells_above = 0 AND cells_right = 0 AND cells_below = 0 THEN 'On the grid that is the same cell and no other.'\n"
	"\t\t\tELSE 'On the grid that is ' || ((cells_left + cells_right + 1) * (cells_above + cells_below + 1)) || ' cells: as far as '\n"
	"\t\t\t\t|| cells_left || ' to the left, ' || cells_above || ' above, ' || cells_right || ' to the right and ' || cells_below || ' below.'\n"
	"\t\t\tEND AS says\n"
	"FROM (\n"
	"\tSELECT *,\n"
	"\t\tCASE WHEN from_left > 0 THEN (from_left - 1) / 16 ELSE -((16 - from_left) / 16) END AS cells_left,\n"
	"\t\tCASE WHEN from_above > 0 THEN (from_above - 1) / 16 ELSE -((16 - from_above) / 16) END AS cells_above,\n"
	"\t\tCASE WHEN from_right > 0 THEN (from_right - 1) / 16 ELSE -((16 - from_right) / 16) END AS cells_right,\n"
	"\t\tCASE WHEN from_below > 0 THEN (from_below - 1) / 16 ELSE -((16 - from_below) / 16) END AS cells_below\n"
	"\tFROM near\n"
	")\n"
	"ORDER BY id, hit_box, hurt_box;",
	"-- Who sends something to the game, or changes its world: somebody at the keys, a program, a language model\n"
	"CREATE TABLE actor (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tname TEXT NOT NULL UNIQUE,\n"
	"\tkind TEXT NOT NULL CHECK (kind IN ('person', 'llm', 'program'))\n"
	");",
	"-- What somebody can be to a game. One can be several of these.\n"
	"CREATE TABLE role (\n"
	"\tname TEXT PRIMARY KEY,\n"
	"\tsays TEXT NOT NULL\n"
	") WITHOUT ROWID;",
	"INSERT INTO role (name, says) VALUES\n"
	"\t('player', 'sends the game what its keys say'),\n"
	"\t('viewer', 'watches a game, or goes through its log'),\n"
	"\t('designer', 'changes the world, while the game runs or between games');",
	"-- Who has been what: the game writes it down when somebody plays, and when somebody changes the world\n"
	"CREATE TABLE member (\n"
	"\tactor INTEGER NOT NULL REFERENCES actor (id),\n"
	"\trole TEXT NOT NULL REFERENCES role (name),\n"
	"\tPRIMARY KEY (actor, role)\n"
	") WITHOUT ROWID;",
	"-- What a line of the log can be: something that is sent to the game, something that the game tells itself, a row that\n"
	"-- gets to another state, something that is changed from outside, or something that the game tunes because of its log\n"
	"CREATE TABLE kind (\n"
	"\tname TEXT PRIMARY KEY,\n"
	"\tsource TEXT NOT NULL CHECK (source IN ('input', 'game', 'state', 'change', 'difficulty')),\n"
	"\tsays TEXT NOT NULL, -- what it is\n"
	"\tstory TEXT NOT NULL -- a sentence for whoever reads along, with # for the number of the row, $ for what is there now and % for what was there before; empty if there is nothing to tell\n"
	") WITHOUT ROWID;",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('left', 'input', 'Swim a cell to the left.', ''),\n"
	"\t('right', 'input', 'Swim a cell to the right.', ''),\n"
	"\t('up', 'input', 'Swim a cell up.', ''),\n"
	"\t('down', 'input', 'Swim a cell down.', ''),\n"
	"\t('sting', 'game', 'A thorn has got to a swimmer.', ''),\n"
	"\t('bite', 'game', 'A swimmer has got to this food.', ''),\n"
	"\t('ate', 'game', 'A swimmer has eaten.', ''),\n"
	"\t('welcome', 'game', 'A swimmer that has eaten enough is where the goal is.', ''),\n"
	"\t('reunite', 'game', 'The swimmer is there.', ''),\n"
	"\t('nip', 'game', 'A trap has got to this swimmer.', ''),\n"
	"\t('nipped', 'game', 'This trap has got to a swimmer.', ''),\n"
	"\t('chase', 'game', 'A swimmer has got to this trap.', ''),\n"
	"\t('food.adrift', 'state', '', ''),\n"
	"\t('food.eaten', 'state', '', 'Food # is eaten.'),\n"
	"\t('goal.waiting', 'state', '', ''),\n"
	"\t('goal.reached', 'state', '', 'The goal is reached.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('thorn.rising', 'state', '', ''),\n"
	"\t('thorn.sinking', 'state', '', ''),\n"
	"\t('trap.resting', 'state', '', ''),\n"
	"\t('trap.snapping', 'state', '', ''),\n"
	"\t('trap.nipping', 'state', '', 'A trap nips the swimmer.'),\n"
	"\t('trap.gone', 'state', '', 'A trap is gone.'),\n"
	"\t('swimmer.swimming', 'state', '', ''),\n"
	"\t('swimmer.stung', 'state', '', 'A thorn stings the swimmer.'),\n"
	"\t('swimmer.drowned', 'state', '', 'The swimmer has no air left.'),\n"
	"\t('swimmer.home', 'state', '', 'The swimmer is at the goal.'),\n"
	"\t('air:x', 'change', 'The x of a row of air has been changed from outside.', 'The x of air # is $ now, and was %.'),\n"
	"\t('air:y', 'change', 'The y of a row of air has been changed from outside.', 'The y of air # is $ now, and was %.'),\n"
	"\t('air+', 'change', 'A row of air has been put into the world from outside.', 'There is a new air, #.'),\n"
	"\t('air-', 'change', 'A row of air has been taken out of the world from outside.', 'Air # is gone.'),\n"
	"\t('wall:x', 'change', 'The x of a row of wall has been changed from outside.', 'The x of wall # is $ now, and was %.'),\n"
	"\t('wall:y', 'change', 'The y of a row of wall has been changed from outside.', 'The y of wall # is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('wall+', 'change', 'A row of wall has been put into the world from outside.', 'There is a new wall, #.'),\n"
	"\t('wall-', 'change', 'A row of wall has been taken out of the world from outside.', 'Wall # is gone.'),\n"
	"\t('food:x', 'change', 'The x of a row of food has been changed from outside.', 'The x of food # is $ now, and was %.'),\n"
	"\t('food:y', 'change', 'The y of a row of food has been changed from outside.', 'The y of food # is $ now, and was %.'),\n"
	"\t('food+', 'change', 'A row of food has been put into the world from outside.', 'There is a new food, #.'),\n"
	"\t('food-', 'change', 'A row of food has been taken out of the world from outside.', 'Food # is gone.'),\n"
	"\t('goal:x', 'change', 'The x of a row of goal has been changed from outside.', 'The x of goal # is $ now, and was %.'),\n"
	"\t('goal:y', 'change', 'The y of a row of goal has been changed from outside.', 'The y of goal # is $ now, and was %.'),\n"
	"\t('goal+', 'change', 'A row of goal has been put into the world from outside.', 'There is a new goal, #.'),\n"
	"\t('goal-', 'change', 'A row of goal has been taken out of the world from outside.', 'Goal # is gone.'),\n"
	"\t('thorn:x', 'change', 'The x of a row of thorn has been changed from outside.', 'The x of thorn # is $ now, and was %.'),\n"
	"\t('thorn:y', 'change', 'The y of a row of thorn has been changed from outside.', 'The y of thorn # is $ now, and was %.'),\n"
	"\t('thorn:next', 'change', 'The next of a row of thorn has been changed from outside.', 'The next of thorn # is $ now, and was %.'),\n"
	"\t('thorn+', 'change', 'A row of thorn has been put into the world from outside.', 'There is a new thorn, #.'),\n"
	"\t('thorn-', 'change', 'A row of thorn has been taken out of the world from outside.', 'Thorn # is gone.'),\n"
	"\t('trap:x', 'change', 'The x of a row of trap has been changed from outside.', 'The x of trap # is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('trap:y', 'change', 'The y of a row of trap has been changed from outside.', 'The y of trap # is $ now, and was %.'),\n"
	"\t('trap:next', 'change', 'The next of a row of trap has been changed from outside.', 'The next of trap # is $ now, and was %.'),\n"
	"\t('trap+', 'change', 'A row of trap has been put into the world from outside.', 'There is a new trap, #.'),\n"
	"\t('trap-', 'change', 'A row of trap has been taken out of the world from outside.', 'Trap # is gone.'),\n"
	"\t('swimmer:x', 'change', 'The x of a row of swimmer has been changed from outside.', 'The x of swimmer # is $ now, and was %.'),\n"
	"\t('swimmer:y', 'change', 'The y of a row of swimmer has been changed from outside.', 'The y of swimmer # is $ now, and was %.'),\n"
	"\t('swimmer:air', 'change', 'The air of a row of swimmer has been changed from outside.', 'The air of swimmer # is $ now, and was %.'),\n"
	"\t('swimmer:sink', 'change', 'The sink of a row of swimmer has been changed from outside.', 'The sink of swimmer # is $ now, and was %.'),\n"
	"\t('swimmer:eaten', 'change', 'The eaten of a row of swimmer has been changed from outside.', 'The eaten of swimmer # is $ now, and was %.'),\n"
	"\t('swimmer+', 'change', 'A row of swimmer has been put into the world from outside.', 'There is a new swimmer, #.'),\n"
	"\t('swimmer-', 'change', 'A row of swimmer has been taken out of the world from outside.', 'Swimmer # is gone.'),\n"
	"\t('tune:sink_every', 'change', 'sink_every has been tuned from outside.', 'sink_every is $ now, and was %.'),\n"
	"\t('tune:breath', 'change', 'breath has been tuned from outside.', 'breath is $ now, and was %.'),\n"
	"\t('tune:drift_every', 'change', 'drift_every has been tuned from outside.', 'drift_every is $ now, and was %.'),\n"
	"\t('tune:hunger', 'change', 'hunger has been tuned from outside.', 'hunger is $ now, and was %.'),\n"
	"\t('tune:snap_every', 'change', 'snap_every has been tuned from outside.', 'snap_every is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('tune:fright', 'change', 'fright has been tuned from outside.', 'fright is $ now, and was %.'),\n"
	"\t('tune:ease', 'change', 'ease has been tuned from outside.', 'ease is $ now, and was %.'),\n"
	"\t('tune:calm', 'change', 'calm has been tuned from outside.', 'calm is $ now, and was %.'),\n"
	"\t('box:x', 'change', 'The x of a box has been changed from outside.', 'The x of box # is $ now, and was %.'),\n"
	"\t('box:y', 'change', 'The y of a box has been changed from outside.', 'The y of box # is $ now, and was %.'),\n"
	"\t('box:w', 'change', 'The w of a box has been changed from outside.', 'The w of box # is $ now, and was %.'),\n"
	"\t('box:h', 'change', 'The h of a box has been changed from outside.', 'The h of box # is $ now, and was %.'),\n"
	"\t('adjust:breath', 'difficulty', 'The game adds something else to breath than it did, because of its log.', 'A swimmer has more air for each time that the game was gone back to: the game adds $ to breath now, and added % before.'),\n"
	"\t('adjust:fright', 'difficulty', 'The game adds something else to fright than it did, because of its log.', 'A nip costs a swimmer less for each nip of the last minute: the game adds $ to fright now, and added % before.');",
	"-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row\n"
	"-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What\n"
	"-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.\n"
	"CREATE TABLE event (\n"
	"\tseq INTEGER PRIMARY KEY, -- in this order\n"
	"\ttick INTEGER NOT NULL, -- in this tick\n"
	"\tactor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself\n"
	"\tkind TEXT NOT NULL CHECK (kind IN ('left', 'right', 'up', 'down', 'sting', 'bite', 'ate', 'welcome', 'reunite', 'nip', 'nipped', 'chase', 'food.adrift', 'food.eaten', 'goal.waiting', 'goal.reached', 'thorn.rising', 'thorn.sinking', 'trap.resting', 'trap.snapping', 'trap.nipping', 'trap.gone', 'swimmer.swimming', 'swimmer.stung', 'swimmer.drowned', 'swimmer.home', 'air:x', 'air:y', 'air+', 'air-', 'wall:x', 'wall:y', 'wall+', 'wall-', 'food:x', 'food:y', 'food+', 'food-', 'goal:x', 'goal:y', 'goal+', 'goal-', 'thorn:x', 'thorn:y', 'thorn:next', 'thorn+', 'thorn-', 'trap:x', 'trap:y', 'trap:next', 'trap+', 'trap-', 'swimmer:x', 'swimmer:y', 'swimmer:air', 'swimmer:sink', 'swimmer:eaten', 'swimmer+', 'swimmer-', 'tune:sink_every', 'tune:breath', 'tune:drift_every', 'tune:hunger', 'tune:snap_every', 'tune:fright', 'tune:ease', 'tune:calm', 'box:x', 'box:y', 'box:w', 'box:h', 'adjust:breath', 'adjust:fright')),\n"
	"\tentity INTEGER NOT NULL DEFAULT 0, -- the row that it is for, or 0: every row that listens\n"
	"\ta INTEGER NOT NULL DEFAULT 0, -- what it carries: of a change, what is there now\n"
	"\tb INTEGER NOT NULL DEFAULT 0, -- and what was there before\n"
	"\tcause INTEGER REFERENCES event (seq) -- the line that it comes of, if that is in the log\n"
	");",
	"-- The lines of a kind, in the order of their ticks: what is counted of the log is found by this, and what is\n"
	"-- counted of its last ticks without reading the rest\n"
	"CREATE INDEX event_by_kind ON event (kind, tick, entity);",
	"-- What happens, a sentence each, and when: minutes and seconds\n"
	"CREATE VIEW story AS\n"
	"SELECT event.seq, event.tick, printf('%d:%02d', event.tick / 1200, event.tick / 20 % 60) AS time,\n"
	"\treplace(replace(replace(kind.story, '#', event.entity), '$', event.a), '%', event.b) AS line\n"
	"FROM event JOIN kind ON kind.name = event.kind\n"
	"WHERE kind.story <> ''\n"
	"ORDER BY event.seq;",
	"-- What was changed from outside, when, and by whom. A game that has none of it was only played.\n"
	"CREATE VIEW change AS\n"
	"SELECT event.seq, event.tick, actor.name AS actor, event.kind, event.entity, event.a AS now, event.b AS was\n"
	"FROM event JOIN kind ON kind.name = event.kind JOIN actor ON actor.id = event.actor\n"
	"WHERE kind.source IN ('change', 'state')\n"
	"ORDER BY event.seq;",
	"-- Where the game was gone back to, to be played on from there in a file of its own, which is this one:\n"
	"-- a row for each time, in the order in which it happened. A game that was never gone back to has none.\n"
	"CREATE TABLE retry (\n"
	"\tid INTEGER PRIMARY KEY, -- the first time, the second, and so on\n"
	"\ttick INTEGER NOT NULL CHECK (tick >= 0), -- the tick that it was gone back to\n"
	"\tplayed INTEGER NOT NULL CHECK (played >= tick), -- how many ticks had been played by then\n"
	"\tactor INTEGER REFERENCES actor (id) -- who went back, if they said who they are\n"
	");",
	"-- How many ticks the file has of the game: what is counted of the log is counted as far as that\n"
	"CREATE VIEW now (tick) AS\n"
	"SELECT CAST(value AS INTEGER) FROM meta WHERE key = 'tick';",
	"-- What the log comes to: a number for each thing that the game counts of it\n"
	"CREATE VIEW tally (id, name, value, says) AS\n"
	"SELECT 1, 'ticks', (SELECT tick FROM now), 'Ticks that the game has been played for'\n"
	"UNION ALL SELECT 2, 'strokes', (SELECT count(*) FROM event WHERE kind IN ('left', 'right', 'up', 'down') AND tick <= (SELECT tick FROM now)), 'Strokes that the swimmer has swum'\n"
	"UNION ALL SELECT 3, 'food', (SELECT count(*) FROM event WHERE kind = 'food.eaten' AND tick <= (SELECT tick FROM now)), 'Food that the swimmer has eaten'\n"
	"UNION ALL SELECT 4, 'nips', (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now)), 'Times that a trap has nipped the swimmer'\n"
	"UNION ALL SELECT 5, 'traps', (SELECT count(*) FROM event WHERE kind = 'trap.gone' AND tick <= (SELECT tick FROM now)), 'Traps that the swimmer has chased off'\n"
	"UNION ALL SELECT 6, 'stings', (SELECT count(*) FROM event WHERE kind = 'swimmer.stung' AND tick <= (SELECT tick FROM now)), 'Times that a thorn has stung the swimmer'\n"
	"UNION ALL SELECT 7, 'back', (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)), 'Times that the game was gone back to, and played on from there';",
	"-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or\n"
	"-- takes from it. It looks at its log once in 20 ticks. `wants` is what the log says is to be added, which is no\n"
	"-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has\n"
	"-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.\n"
	"CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS\n"
	"SELECT 1, 'breath', 0, 300, 'A swimmer has more air for each time that the game was gone back to.',\n"
	"\tmax(0, min(300, (SELECT value FROM tunable WHERE name = 'ease') * (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)))),\n"
	"\tcoalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0),\n"
	"\t(SELECT value FROM tunable WHERE name = 'breath') + coalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0)\n"
	"UNION ALL SELECT 2, 'fright', -150, 0, 'A nip costs a swimmer less for each nip of the last minute.',\n"
	"\tmax(-150, min(0, 0 - (SELECT value FROM tunable WHERE name = 'calm') * (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now) AND tick > (SELECT tick FROM now) - 1200))),\n"
	"\tcoalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0),\n"
	"\t(SELECT value FROM tunable WHERE name = 'fright') + coalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0);",
	"-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to\n"
	"CREATE VIEW tuned (name, value, adds, comes_to) AS\n"
	"SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)\n"
	"FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;",
	"-- A swimmer is never in rock. So this has to be empty.\n"
	"CREATE VIEW broken_swimmer_in_rock AS\n"
	"SELECT mine.id AS swimmer, its.id AS wall\n"
	"FROM swimmer AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;",
	"-- Nor is a thorn. So this has to be empty.\n"
	"CREATE VIEW broken_thorn_in_rock AS\n"
	"SELECT mine.id AS thorn, its.id AS wall\n"
	"FROM thorn AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;",
	NULL
};

/* ---- the machines ---- */

static bool trial_some_1(const trial_world *w, const trial_thorn *mine)
{
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *that = &w->swimmer[i];
		if (that->state == TRIAL_SWIMMER_SWIMMING && that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool trial_some_2(const trial_world *w, const trial_thorn *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y - 1) return true;
	}
	return false;
}

static bool trial_some_3(const trial_world *w, const trial_thorn *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y + 1) return true;
	}
	return false;
}

static bool trial_some_4(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nair; i++) {
		const trial_air *that = &w->air[i];
		if (that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool trial_some_5(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y + 1) return true;
	}
	return false;
}

static bool trial_some_6(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nthorn; i++) {
		const trial_thorn *that = &w->thorn[i];
		if (that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool trial_some_7(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x - 1 && that->y == mine->y) return true;
	}
	return false;
}

static bool trial_some_8(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x + 1 && that->y == mine->y) return true;
	}
	return false;
}

static bool trial_some_9(const trial_world *w, const trial_swimmer *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const trial_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y - 1) return true;
	}
	return false;
}

static void trial_apply(void *world, const slop_event *event, slop_out *out)
{
	trial_world *w = world;
	switch (event->kind) {
	case TRIAL_TICK:
		for (int64_t i = 0; i < w->nthorn; i++) {
			trial_thorn *row = &w->thorn[i];
			const trial_thorn was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_THORN_RISING && w->now >= mine->next && !trial_some_1(w, mine) && mine->y > 1 && !trial_some_2(w, mine)) {
				row->y = mine->y - 1;
				row->next = w->now + w->tune.drift_every;
				w->thorn_changed = true;
			} else if (mine->state == TRIAL_THORN_RISING && w->now >= mine->next && !trial_some_1(w, mine)) {
				row->next = w->now + w->tune.drift_every;
				row->state = TRIAL_THORN_SINKING;
				slop_became(out, TRIAL_BECAME_THORN + TRIAL_THORN_SINKING, mine->id);
				w->thorn_changed = true;
			} else if (mine->state == TRIAL_THORN_SINKING && w->now >= mine->next && !trial_some_1(w, mine) && !trial_some_3(w, mine)) {
				row->y = mine->y + 1;
				row->next = w->now + w->tune.drift_every;
				w->thorn_changed = true;
			} else if (mine->state == TRIAL_THORN_SINKING && w->now >= mine->next && !trial_some_1(w, mine)) {
				row->next = w->now + w->tune.drift_every;
				row->state = TRIAL_THORN_RISING;
				slop_became(out, TRIAL_BECAME_THORN + TRIAL_THORN_RISING, mine->id);
				w->thorn_changed = true;
			}
		}
		for (int64_t i = 0; i < w->ntrap; i++) {
			trial_trap *row = &w->trap[i];
			const trial_trap was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_TRAP_RESTING && w->now >= mine->next) {
				row->next = w->now + w->tune.snap_every;
				row->state = TRIAL_TRAP_SNAPPING;
				slop_became(out, TRIAL_BECAME_TRAP + TRIAL_TRAP_SNAPPING, mine->id);
				w->trap_changed = true;
			} else if ((mine->state == TRIAL_TRAP_SNAPPING || mine->state == TRIAL_TRAP_NIPPING) && w->now >= mine->next) {
				row->next = w->now + w->tune.snap_every;
				row->state = TRIAL_TRAP_RESTING;
				slop_became(out, TRIAL_BECAME_TRAP + TRIAL_TRAP_RESTING, mine->id);
				w->trap_changed = true;
			}
		}
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING && !trial_some_4(w, mine) && w->now - mine->air > w->tune.breath + w->adds.breath) {
				row->state = TRIAL_SWIMMER_DROWNED;
				slop_became(out, TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_DROWNED, mine->id);
				w->swimmer_changed = true;
			} else if (mine->state == TRIAL_SWIMMER_SWIMMING && w->now >= mine->sink && !trial_some_5(w, mine) && !trial_some_6(w, mine)) {
				row->y = mine->y + 1;
				row->sink = w->now + w->tune.sink_every;
				row->air = trial_some_4(w, mine) ? w->now : mine->air;
				w->swimmer_changed = true;
			} else if (mine->state == TRIAL_SWIMMER_SWIMMING && trial_some_4(w, mine)) {
				row->air = w->now;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_LEFT:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING && !trial_some_7(w, mine)) {
				row->x = mine->x - 1;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_RIGHT:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING && !trial_some_8(w, mine)) {
				row->x = mine->x + 1;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_UP:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING && mine->y > 0 && !trial_some_9(w, mine)) {
				row->y = mine->y - 1;
				row->sink = w->now + w->tune.sink_every;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_DOWN:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING && !trial_some_5(w, mine)) {
				row->y = mine->y + 1;
				row->sink = w->now + w->tune.sink_every;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_STING:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING) {
				row->state = TRIAL_SWIMMER_STUNG;
				slop_became(out, TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_STUNG, mine->id);
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_BITE:
		for (int64_t i = 0; i < w->nfood; i++) {
			trial_food *row = &w->food[i];
			const trial_food was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_FOOD_ADRIFT) {
				row->state = TRIAL_FOOD_EATEN;
				slop_became(out, TRIAL_BECAME_FOOD + TRIAL_FOOD_EATEN, mine->id);
				w->food_changed = true;
			}
		}
		break;
	case TRIAL_ATE:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING) {
				row->eaten = mine->eaten + 1;
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_WELCOME:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING) {
				row->state = TRIAL_SWIMMER_HOME;
				slop_became(out, TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_HOME, mine->id);
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_REUNITE:
		for (int64_t i = 0; i < w->ngoal; i++) {
			trial_goal *row = &w->goal[i];
			const trial_goal was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_GOAL_WAITING) {
				row->state = TRIAL_GOAL_REACHED;
				slop_became(out, TRIAL_BECAME_GOAL + TRIAL_GOAL_REACHED, mine->id);
				w->goal_changed = true;
			}
		}
		break;
	case TRIAL_NIP:
		for (int64_t i = 0; i < w->nswimmer; i++) {
			trial_swimmer *row = &w->swimmer[i];
			const trial_swimmer was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_SWIMMER_SWIMMING) {
				row->air = mine->air - (w->tune.fright + w->adds.fright);
				w->swimmer_changed = true;
			}
		}
		break;
	case TRIAL_NIPPED:
		for (int64_t i = 0; i < w->ntrap; i++) {
			trial_trap *row = &w->trap[i];
			const trial_trap was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_TRAP_SNAPPING) {
				row->state = TRIAL_TRAP_NIPPING;
				slop_became(out, TRIAL_BECAME_TRAP + TRIAL_TRAP_NIPPING, mine->id);
				w->trap_changed = true;
			}
		}
		break;
	case TRIAL_CHASE:
		for (int64_t i = 0; i < w->ntrap; i++) {
			trial_trap *row = &w->trap[i];
			const trial_trap was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == TRIAL_TRAP_RESTING) {
				row->state = TRIAL_TRAP_GONE;
				slop_became(out, TRIAL_BECAME_TRAP + TRIAL_TRAP_GONE, mine->id);
				w->trap_changed = true;
			}
		}
		break;
	default:
		break;
	}
}

static void trial_rules(void *world, slop_out *out)
{
	const trial_world *w = world;
	/* sting: A thorn gets to a swimmer. */
	for (int64_t i = 0; i < w->nthorn; i++) {
		const trial_thorn *mine = &w->thorn[i];
		for (int64_t j = 0; j < w->nswimmer; j++) {
			const trial_swimmer *its = &w->swimmer[j];
			if (its->state == TRIAL_SWIMMER_SWIMMING && slop_touch(&w->box[TRIAL_BOX_THORN_HIT + mine->state], mine->x, mine->y, &w->box[TRIAL_BOX_SWIMMER_HURT + its->state], its->x, its->y, TRIAL_CELL)) {
				slop_emit(out, TRIAL_STING, its->id, 0, 0);
			}
		}
	}
	/* eat: A swimmer gets to food. */
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		for (int64_t j = 0; j < w->nfood; j++) {
			const trial_food *its = &w->food[j];
			if (mine->state == TRIAL_SWIMMER_SWIMMING && its->state == TRIAL_FOOD_ADRIFT && slop_touch(&w->box[TRIAL_BOX_SWIMMER_HIT + mine->state], mine->x, mine->y, &w->box[TRIAL_BOX_FOOD_HURT + its->state], its->x, its->y, TRIAL_CELL)) {
				slop_emit(out, TRIAL_BITE, its->id, 0, 0);
				slop_emit(out, TRIAL_ATE, mine->id, 0, 0);
			}
		}
	}
	/* welcome: A swimmer that has eaten enough gets to the goal. */
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		for (int64_t j = 0; j < w->ngoal; j++) {
			const trial_goal *its = &w->goal[j];
			if (mine->state == TRIAL_SWIMMER_SWIMMING && its->state == TRIAL_GOAL_WAITING && mine->eaten >= w->tune.hunger && slop_touch(&w->box[TRIAL_BOX_SWIMMER_HIT + mine->state], mine->x, mine->y, &w->box[TRIAL_BOX_GOAL_HURT + its->state], its->x, its->y, TRIAL_CELL)) {
				slop_emit(out, TRIAL_WELCOME, mine->id, 0, 0);
				slop_emit(out, TRIAL_REUNITE, its->id, 0, 0);
			}
		}
	}
	/* nip: A trap gets to a swimmer. */
	for (int64_t i = 0; i < w->ntrap; i++) {
		const trial_trap *mine = &w->trap[i];
		for (int64_t j = 0; j < w->nswimmer; j++) {
			const trial_swimmer *its = &w->swimmer[j];
			if (mine->state == TRIAL_TRAP_SNAPPING && its->state == TRIAL_SWIMMER_SWIMMING && slop_touch(&w->box[TRIAL_BOX_TRAP_HIT + mine->state], mine->x, mine->y, &w->box[TRIAL_BOX_SWIMMER_HURT + its->state], its->x, its->y, TRIAL_CELL)) {
				slop_emit(out, TRIAL_NIP, its->id, 0, 0);
				slop_emit(out, TRIAL_NIPPED, mine->id, 0, 0);
			}
		}
	}
	/* chase: A swimmer gets to a trap. */
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		for (int64_t j = 0; j < w->ntrap; j++) {
			const trial_trap *its = &w->trap[j];
			if (mine->state == TRIAL_SWIMMER_SWIMMING && its->state == TRIAL_TRAP_RESTING && slop_touch(&w->box[TRIAL_BOX_SWIMMER_HIT + mine->state], mine->x, mine->y, &w->box[TRIAL_BOX_TRAP_HURT + its->state], its->x, its->y, TRIAL_CELL)) {
				slop_emit(out, TRIAL_CHASE, its->id, 0, 0);
			}
		}
	}
}

static const char *trial_broken(const void *world)
{
	const trial_world *w = world;
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		if (!(mine->eaten >= 0)) return "swimmer.eaten";
	}
	/* swimmer_in_rock: A swimmer is never in rock. */
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		for (int64_t j = 0; j < w->nwall; j++) {
			const trial_wall *its = &w->wall[j];
			if (mine->x == its->x && mine->y == its->y) return "swimmer_in_rock";
		}
	}
	/* thorn_in_rock: Nor is a thorn. */
	for (int64_t i = 0; i < w->nthorn; i++) {
		const trial_thorn *mine = &w->thorn[i];
		for (int64_t j = 0; j < w->nwall; j++) {
			const trial_wall *its = &w->wall[j];
			if (mine->x == its->x && mine->y == its->y) return "thorn_in_rock";
		}
	}
	return NULL;
}

static int trial_outcome(const void *world)
{
	const trial_world *w = world;
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		if (mine->state == TRIAL_SWIMMER_HOME) return 1;
	}
	for (int64_t i = 0; i < w->nswimmer; i++) {
		const trial_swimmer *mine = &w->swimmer[i];
		if (mine->state == TRIAL_SWIMMER_STUNG || mine->state == TRIAL_SWIMMER_DROWNED) return 2;
	}
	return 0;
}

static void trial_status(const void *world, char *line, size_t size)
{
	const trial_world *w = world;
	const trial_swimmer *mine = w->swimmer;
	if (!w->nswimmer) {
		if (size) line[0] = 0;
		return;
	}
	snprintf(line, size, "air %lld  food %lld", (long long)((w->tune.breath + w->adds.breath - (w->now - mine->air)) / 20), (long long)(mine->eaten));
}

/* ---- what it counts of its log ---- */

static const slop_count trial_counts[] = {
	{ "ticks", "Ticks that the game has been played for",
	  "SELECT ?1" },
	{ "strokes", "Strokes that the swimmer has swum",
	  "SELECT (SELECT count(*) FROM event WHERE kind IN ('left', 'right', 'up', 'down') AND seq <= ?2)" },
	{ "food", "Food that the swimmer has eaten",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'food.eaten' AND seq <= ?2)" },
	{ "nips", "Times that a trap has nipped the swimmer",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'nip' AND seq <= ?2)" },
	{ "traps", "Traps that the swimmer has chased off",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'trap.gone' AND seq <= ?2)" },
	{ "stings", "Times that a thorn has stung the swimmer",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'swimmer.stung' AND seq <= ?2)" },
	{ "back", "Times that the game was gone back to, and played on from there",
	  "SELECT (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= ?1)" }
};

/* ---- how hard it is, as far as that follows from the log ---- */

static const int trial_breath_takes[] = { 6 }; /* ease */

static const int trial_fright_takes[] = { 7 }; /* calm */

static const slop_adjustment trial_adjustments[] = {
	{ 1, offsetof(trial_world, adds.breath), TRIAL_ADJUSTS + 0, 0, 300,
	  "SELECT ?2 * (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= ?1)",
	  1, trial_breath_takes },
	{ 5, offsetof(trial_world, adds.fright), TRIAL_ADJUSTS + 1, -150, 0,
	  "SELECT 0 - ?2 * (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= ?1 AND tick > ?1 - 1200)",
	  1, trial_fright_takes }
};

const slop_game trial_game = {
	"trial", "Trial", "A swimmer has to eat, to breathe, and to get to the goal.",
	20,
	24, 12, 16,
	trial_sql,
	"a729e75e814362b5",
	TRIAL_KINDS, trial_kinds,
	12, trial_keys,
	8, trial_tables, 7,
	8, trial_tunables,
	7, trial_counts,
	20, 2, trial_adjustments,
	2, trial_outcomes,
	sizeof(trial_world),
	trial_apply, trial_rules, trial_broken, trial_outcome, trial_status
};

/*
 * Lagoon -- its tables, its world as it begins, and its machines (see lagoon.h).
 *
 * SlopBlaster's schema wrote this from games/lagoon/Lagoon.scala.  To change it, change that, and run
 * "make gen".
 */
#include "lagoon.h"

/* ---- the tables, and where a world has their rows ---- */

static const slop_column lagoon_air_columns[] = {
	{ "x", offsetof(lagoon_air, x), NULL, 0 },
	{ "y", offsetof(lagoon_air, y), NULL, 0 }
};

static const slop_column lagoon_wall_columns[] = {
	{ "x", offsetof(lagoon_wall, x), NULL, 0 },
	{ "y", offsetof(lagoon_wall, y), NULL, 0 }
};

static const char *const lagoon_krill_states[] = { "adrift", "eaten" };
static const slop_column lagoon_krill_columns[] = {
	{ "state", offsetof(lagoon_krill, state), lagoon_krill_states, 2 },
	{ "x", offsetof(lagoon_krill, x), NULL, 0 },
	{ "y", offsetof(lagoon_krill, y), NULL, 0 }
};

static const char *const lagoon_mother_states[] = { "waiting", "together" };
static const slop_column lagoon_mother_columns[] = {
	{ "state", offsetof(lagoon_mother, state), lagoon_mother_states, 2 },
	{ "x", offsetof(lagoon_mother, x), NULL, 0 },
	{ "y", offsetof(lagoon_mother, y), NULL, 0 }
};

static const char *const lagoon_jelly_states[] = { "rising", "sinking" };
static const slop_column lagoon_jelly_columns[] = {
	{ "state", offsetof(lagoon_jelly, state), lagoon_jelly_states, 2 },
	{ "x", offsetof(lagoon_jelly, x), NULL, 0 },
	{ "y", offsetof(lagoon_jelly, y), NULL, 0 },
	{ "next", offsetof(lagoon_jelly, next), NULL, 0 }
};

static const char *const lagoon_crab_states[] = { "resting", "snapping", "nipping", "gone" };
static const slop_column lagoon_crab_columns[] = {
	{ "state", offsetof(lagoon_crab, state), lagoon_crab_states, 4 },
	{ "x", offsetof(lagoon_crab, x), NULL, 0 },
	{ "y", offsetof(lagoon_crab, y), NULL, 0 },
	{ "next", offsetof(lagoon_crab, next), NULL, 0 }
};

static const char *const lagoon_calf_states[] = { "swimming", "stung", "drowned", "home" };
static const slop_column lagoon_calf_columns[] = {
	{ "state", offsetof(lagoon_calf, state), lagoon_calf_states, 4 },
	{ "x", offsetof(lagoon_calf, x), NULL, 0 },
	{ "y", offsetof(lagoon_calf, y), NULL, 0 },
	{ "air", offsetof(lagoon_calf, air), NULL, 0 },
	{ "sink", offsetof(lagoon_calf, sink), NULL, 0 },
	{ "eaten", offsetof(lagoon_calf, eaten), NULL, 0 }
};

static const slop_column lagoon_box_columns[] = {
	{ "x", offsetof(slop_box, x), NULL, 0 },
	{ "y", offsetof(slop_box, y), NULL, 0 },
	{ "w", offsetof(slop_box, w), NULL, 0 },
	{ "h", offsetof(slop_box, h), NULL, 0 }
};

static const slop_table lagoon_tables[] = {
	{ "air", sizeof(lagoon_air), offsetof(lagoon_world, air), offsetof(lagoon_world, nair), offsetof(lagoon_world, air_changed),
	  2, lagoon_air_columns, 0, 1, -1, "~", 0, -1, -1, -1 },
	{ "wall", sizeof(lagoon_wall), offsetof(lagoon_world, wall), offsetof(lagoon_world, nwall), offsetof(lagoon_world, wall_changed),
	  2, lagoon_wall_columns, 0, 1, -1, "#", 0, -1, -1, -1 },
	{ "krill", sizeof(lagoon_krill), offsetof(lagoon_world, krill), offsetof(lagoon_world, nkrill), offsetof(lagoon_world, krill_changed),
	  3, lagoon_krill_columns, 1, 2, 0, "* ", 0, LAGOON_BOX_KRILL_BODY, -1, LAGOON_BOX_KRILL_HURT },
	{ "mother", sizeof(lagoon_mother), offsetof(lagoon_world, mother), offsetof(lagoon_world, nmother), offsetof(lagoon_world, mother_changed),
	  3, lagoon_mother_columns, 1, 2, 0, "MM", 0, LAGOON_BOX_MOTHER_BODY, -1, LAGOON_BOX_MOTHER_HURT },
	{ "jelly", sizeof(lagoon_jelly), offsetof(lagoon_world, jelly), offsetof(lagoon_world, njelly), offsetof(lagoon_world, jelly_changed),
	  4, lagoon_jelly_columns, 1, 2, 0, "jj", 0, LAGOON_BOX_JELLY_BODY, LAGOON_BOX_JELLY_HIT, -1 },
	{ "crab", sizeof(lagoon_crab), offsetof(lagoon_world, crab), offsetof(lagoon_world, ncrab), offsetof(lagoon_world, crab_changed),
	  4, lagoon_crab_columns, 1, 2, 0, "yYY ", 0, LAGOON_BOX_CRAB_BODY, LAGOON_BOX_CRAB_HIT, LAGOON_BOX_CRAB_HURT },
	{ "calf", sizeof(lagoon_calf), offsetof(lagoon_world, calf), offsetof(lagoon_world, ncalf), offsetof(lagoon_world, calf_changed),
	  6, lagoon_calf_columns, 1, 2, 0, "cxxc", 0, LAGOON_BOX_CALF_BODY, LAGOON_BOX_CALF_HIT, LAGOON_BOX_CALF_HURT },
	{ "box", sizeof(slop_box), offsetof(lagoon_world, box), offsetof(lagoon_world, nbox), offsetof(lagoon_world, box_changed),
	  4, lagoon_box_columns, -1, -1, -1, NULL, LAGOON_BOXES, -1, -1, -1 }
};

static const slop_tunable lagoon_tunables[] = {
	{ "sink_every", offsetof(lagoon_world, tune.sink_every) },
	{ "breath", offsetof(lagoon_world, tune.breath) },
	{ "drift_every", offsetof(lagoon_world, tune.drift_every) },
	{ "hunger", offsetof(lagoon_world, tune.hunger) },
	{ "snap_every", offsetof(lagoon_world, tune.snap_every) },
	{ "fright", offsetof(lagoon_world, tune.fright) },
	{ "ease", offsetof(lagoon_world, tune.ease) },
	{ "calm", offsetof(lagoon_world, tune.calm) }
};

/* ---- the lines of the log, the keys, and how it can end ---- */

static const slop_kind lagoon_kinds[] = {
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
	{ "krill.adrift", SLOP_STATE, "" },
	{ "krill.eaten", SLOP_STATE, "Krill # is eaten." },
	{ "mother.waiting", SLOP_STATE, "" },
	{ "mother.together", SLOP_STATE, "The mother has her calf back." },
	{ "jelly.rising", SLOP_STATE, "" },
	{ "jelly.sinking", SLOP_STATE, "" },
	{ "crab.resting", SLOP_STATE, "" },
	{ "crab.snapping", SLOP_STATE, "" },
	{ "crab.nipping", SLOP_STATE, "A crab nips the calf." },
	{ "crab.gone", SLOP_STATE, "A crab scuttles off." },
	{ "calf.swimming", SLOP_STATE, "" },
	{ "calf.stung", SLOP_STATE, "A jellyfish stings the calf." },
	{ "calf.drowned", SLOP_STATE, "The calf has no air left." },
	{ "calf.home", SLOP_STATE, "The calf is with its mother." },
	{ "air:x", SLOP_CHANGE, "The x of air # is $ now, and was %." },
	{ "air:y", SLOP_CHANGE, "The y of air # is $ now, and was %." },
	{ "air+", SLOP_CHANGE, "There is a new air, #." },
	{ "air-", SLOP_CHANGE, "Air # is gone." },
	{ "wall:x", SLOP_CHANGE, "The x of wall # is $ now, and was %." },
	{ "wall:y", SLOP_CHANGE, "The y of wall # is $ now, and was %." },
	{ "wall+", SLOP_CHANGE, "There is a new wall, #." },
	{ "wall-", SLOP_CHANGE, "Wall # is gone." },
	{ "krill:x", SLOP_CHANGE, "The x of krill # is $ now, and was %." },
	{ "krill:y", SLOP_CHANGE, "The y of krill # is $ now, and was %." },
	{ "krill+", SLOP_CHANGE, "There is a new krill, #." },
	{ "krill-", SLOP_CHANGE, "Krill # is gone." },
	{ "mother:x", SLOP_CHANGE, "The x of mother # is $ now, and was %." },
	{ "mother:y", SLOP_CHANGE, "The y of mother # is $ now, and was %." },
	{ "mother+", SLOP_CHANGE, "There is a new mother, #." },
	{ "mother-", SLOP_CHANGE, "Mother # is gone." },
	{ "jelly:x", SLOP_CHANGE, "The x of jelly # is $ now, and was %." },
	{ "jelly:y", SLOP_CHANGE, "The y of jelly # is $ now, and was %." },
	{ "jelly:next", SLOP_CHANGE, "The next of jelly # is $ now, and was %." },
	{ "jelly+", SLOP_CHANGE, "There is a new jelly, #." },
	{ "jelly-", SLOP_CHANGE, "Jelly # is gone." },
	{ "crab:x", SLOP_CHANGE, "The x of crab # is $ now, and was %." },
	{ "crab:y", SLOP_CHANGE, "The y of crab # is $ now, and was %." },
	{ "crab:next", SLOP_CHANGE, "The next of crab # is $ now, and was %." },
	{ "crab+", SLOP_CHANGE, "There is a new crab, #." },
	{ "crab-", SLOP_CHANGE, "Crab # is gone." },
	{ "calf:x", SLOP_CHANGE, "The x of calf # is $ now, and was %." },
	{ "calf:y", SLOP_CHANGE, "The y of calf # is $ now, and was %." },
	{ "calf:air", SLOP_CHANGE, "The air of calf # is $ now, and was %." },
	{ "calf:sink", SLOP_CHANGE, "The sink of calf # is $ now, and was %." },
	{ "calf:eaten", SLOP_CHANGE, "The eaten of calf # is $ now, and was %." },
	{ "calf+", SLOP_CHANGE, "There is a new calf, #." },
	{ "calf-", SLOP_CHANGE, "Calf # is gone." },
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
	{ "adjust:breath", SLOP_DIFFICULTY, "A calf has more air for each time that the game was gone back to: the game adds $ to breath now, and added % before." },
	{ "adjust:fright", SLOP_DIFFICULTY, "A nip costs a calf less for each nip of the last minute: the game adds $ to fright now, and added % before." }
};

static const slop_key lagoon_keys[] = {
	{ "left", LAGOON_LEFT },
	{ "a", LAGOON_LEFT },
	{ "h", LAGOON_LEFT },
	{ "right", LAGOON_RIGHT },
	{ "d", LAGOON_RIGHT },
	{ "l", LAGOON_RIGHT },
	{ "up", LAGOON_UP },
	{ "w", LAGOON_UP },
	{ "k", LAGOON_UP },
	{ "down", LAGOON_DOWN },
	{ "s", LAGOON_DOWN },
	{ "j", LAGOON_DOWN }
};

static const slop_outcome lagoon_outcomes[] = {
	{ "won", "The calf is with its mother." },
	{ "lost", "The calf is gone." }
};

/* ---- lagoon.sql, a statement each ---- */

static const char *const lagoon_sql[] = {
	"-- Lagoon: A gray whale calf has to eat, to breathe, and to find its mother.\n"
	"--\n"
	"-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from\n"
	"-- games/lagoon/Lagoon.scala: to change it, change that, and run \"make gen\". It takes SQLite 3.25 or later.",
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
	"\t('sink_every', 12, 'ticks until a calf that does nothing is one cell deeper'),\n"
	"\t('breath', 600, 'ticks that a calf can stay away from the air'),\n"
	"\t('drift_every', 8, 'ticks from one cell of a jellyfish''s way to the next'),\n"
	"\t('hunger', 5, 'krill that a calf has to eat before its mother takes it along'),\n"
	"\t('snap_every', 100, 'ticks that a crab snaps for, and then rests for'),\n"
	"\t('fright', 200, 'ticks of air that a nip costs a calf'),\n"
	"\t('ease', 100, 'ticks of air more that a calf has for each time that the game was gone back to'),\n"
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
	"-- A cell at the surface, where a calf can breathe\n"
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
	"CREATE TABLE krill (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'adrift' CHECK (state IN ('adrift', 'eaten')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO krill (id, state, x, y) VALUES\n"
	"\t(1, 'adrift', 19, 2),\n"
	"\t(2, 'adrift', 3, 4),\n"
	"\t(3, 'adrift', 3, 8),\n"
	"\t(4, 'adrift', 20, 8),\n"
	"\t(5, 'adrift', 14, 10);",
	"-- Where the calf has to get to, once it has eaten\n"
	"CREATE TABLE mother (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'waiting' CHECK (state IN ('waiting', 'together')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO mother (id, state, x, y) VALUES\n"
	"\t(1, 'waiting', 3, 10);",
	"-- A jellyfish, which goes up and down, and stings\n"
	"CREATE TABLE jelly (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'rising' CHECK (state IN ('rising', 'sinking')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tnext INTEGER NOT NULL DEFAULT 0 CHECK (typeof(next) = 'integer') -- the tick of its next move\n"
	");",
	"INSERT INTO jelly (id, state, x, y, next) VALUES\n"
	"\t(1, 'rising', 7, 5, 0),\n"
	"\t(2, 'rising', 16, 5, 0),\n"
	"\t(3, 'sinking', 13, 8, 0);",
	"-- A crab on its ledge, which snaps for a while, and then rests\n"
	"CREATE TABLE crab (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'resting' CHECK (state IN ('resting', 'snapping', 'nipping', 'gone')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tnext INTEGER NOT NULL DEFAULT 100 CHECK (typeof(next) = 'integer') -- the tick in which it begins to rest, or to snap again\n"
	");",
	"INSERT INTO crab (id, state, x, y, next) VALUES\n"
	"\t(1, 'snapping', 18, 2, 100);",
	"-- The gray whale calf that somebody plays\n"
	"CREATE TABLE calf (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'swimming' CHECK (state IN ('swimming', 'stung', 'drowned', 'home')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tair INTEGER NOT NULL DEFAULT 0 CHECK (typeof(air) = 'integer'), -- the tick of its last breath\n"
	"\tsink INTEGER NOT NULL DEFAULT 12 CHECK (typeof(sink) = 'integer'), -- the tick in which it sinks by a cell, if nobody does anything\n"
	"\teaten INTEGER NOT NULL DEFAULT 0 CHECK (typeof(eaten) = 'integer' AND eaten >= 0) -- so much krill it has eaten\n"
	");",
	"INSERT INTO calf (id, state, x, y, air, sink, eaten) VALUES\n"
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
	"\t(1, 'krill', '', 'body', 'target', 0, 0, 16, 16),\n"
	"\t(2, 'krill', 'adrift', 'hurt', 'target', 0, 0, 16, 16),\n"
	"\t(3, 'krill', 'eaten', 'hurt', 'target', 0, 0, 0, 0),\n"
	"\t(4, 'mother', '', 'body', 'target', 0, 0, 16, 16),\n"
	"\t(5, 'mother', 'waiting', 'hurt', 'target', 0, 0, 16, 16),\n"
	"\t(6, 'mother', 'together', 'hurt', 'target', 0, 0, 0, 0),\n"
	"\t(7, 'jelly', '', 'body', 'hazard', 0, 0, 16, 16),\n"
	"\t(8, 'jelly', 'rising', 'hit', 'hazard', 4, 4, 8, 8),\n"
	"\t(9, 'jelly', 'sinking', 'hit', 'hazard', 4, 4, 8, 8),\n"
	"\t(10, 'crab', '', 'body', 'enemy', 0, 0, 16, 16),\n"
	"\t(11, 'crab', 'resting', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(12, 'crab', 'snapping', 'hit', 'enemy', 4, 4, 8, 8),\n"
	"\t(13, 'crab', 'nipping', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(14, 'crab', 'gone', 'hit', 'enemy', 0, 0, 0, 0),\n"
	"\t(15, 'crab', 'resting', 'hurt', 'enemy', -4, 0, 24, 16),\n"
	"\t(16, 'crab', 'snapping', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(17, 'crab', 'nipping', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(18, 'crab', 'gone', 'hurt', 'enemy', 0, 0, 0, 0),\n"
	"\t(19, 'calf', '', 'body', 'player', 0, 0, 16, 16),\n"
	"\t(20, 'calf', 'swimming', 'hit', 'player', 0, 0, 16, 16),\n"
	"\t(21, 'calf', 'stung', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(22, 'calf', 'drowned', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(23, 'calf', 'home', 'hit', 'player', 0, 0, 0, 0),\n"
	"\t(24, 'calf', 'swimming', 'hurt', 'player', 6, 6, 4, 4),\n"
	"\t(25, 'calf', 'stung', 'hurt', 'player', 0, 0, 0, 0),\n"
	"\t(26, 'calf', 'drowned', 'hurt', 'player', 0, 0, 0, 0),\n"
	"\t(27, 'calf', 'home', 'hurt', 'player', 0, 0, 0, 0);",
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
	"\t(1, 'sting', 'jelly', 'calf', 'A jellyfish gets to a calf.'),\n"
	"\t(2, 'eat', 'calf', 'krill', 'A calf gets to krill.'),\n"
	"\t(3, 'welcome', 'calf', 'mother', 'A calf that has eaten enough gets to its mother.'),\n"
	"\t(4, 'nip', 'crab', 'calf', 'A crab gets to a calf.'),\n"
	"\t(5, 'chase', 'calf', 'crab', 'A calf gets to a crab.');",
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
	"\t('sting', 'game', 'A jellyfish has got to a calf.', ''),\n"
	"\t('bite', 'game', 'A calf has got to this krill.', ''),\n"
	"\t('ate', 'game', 'A calf has eaten.', ''),\n"
	"\t('welcome', 'game', 'A calf that has eaten enough is where its mother is.', ''),\n"
	"\t('reunite', 'game', 'Her calf is back.', ''),\n"
	"\t('nip', 'game', 'A crab has got to this calf.', ''),\n"
	"\t('nipped', 'game', 'This crab has got to a calf.', ''),\n"
	"\t('chase', 'game', 'A calf has got to this crab.', ''),\n"
	"\t('krill.adrift', 'state', '', ''),\n"
	"\t('krill.eaten', 'state', '', 'Krill # is eaten.'),\n"
	"\t('mother.waiting', 'state', '', ''),\n"
	"\t('mother.together', 'state', '', 'The mother has her calf back.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('jelly.rising', 'state', '', ''),\n"
	"\t('jelly.sinking', 'state', '', ''),\n"
	"\t('crab.resting', 'state', '', ''),\n"
	"\t('crab.snapping', 'state', '', ''),\n"
	"\t('crab.nipping', 'state', '', 'A crab nips the calf.'),\n"
	"\t('crab.gone', 'state', '', 'A crab scuttles off.'),\n"
	"\t('calf.swimming', 'state', '', ''),\n"
	"\t('calf.stung', 'state', '', 'A jellyfish stings the calf.'),\n"
	"\t('calf.drowned', 'state', '', 'The calf has no air left.'),\n"
	"\t('calf.home', 'state', '', 'The calf is with its mother.'),\n"
	"\t('air:x', 'change', 'The x of a row of air has been changed from outside.', 'The x of air # is $ now, and was %.'),\n"
	"\t('air:y', 'change', 'The y of a row of air has been changed from outside.', 'The y of air # is $ now, and was %.'),\n"
	"\t('air+', 'change', 'A row of air has been put into the world from outside.', 'There is a new air, #.'),\n"
	"\t('air-', 'change', 'A row of air has been taken out of the world from outside.', 'Air # is gone.'),\n"
	"\t('wall:x', 'change', 'The x of a row of wall has been changed from outside.', 'The x of wall # is $ now, and was %.'),\n"
	"\t('wall:y', 'change', 'The y of a row of wall has been changed from outside.', 'The y of wall # is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('wall+', 'change', 'A row of wall has been put into the world from outside.', 'There is a new wall, #.'),\n"
	"\t('wall-', 'change', 'A row of wall has been taken out of the world from outside.', 'Wall # is gone.'),\n"
	"\t('krill:x', 'change', 'The x of a row of krill has been changed from outside.', 'The x of krill # is $ now, and was %.'),\n"
	"\t('krill:y', 'change', 'The y of a row of krill has been changed from outside.', 'The y of krill # is $ now, and was %.'),\n"
	"\t('krill+', 'change', 'A row of krill has been put into the world from outside.', 'There is a new krill, #.'),\n"
	"\t('krill-', 'change', 'A row of krill has been taken out of the world from outside.', 'Krill # is gone.'),\n"
	"\t('mother:x', 'change', 'The x of a row of mother has been changed from outside.', 'The x of mother # is $ now, and was %.'),\n"
	"\t('mother:y', 'change', 'The y of a row of mother has been changed from outside.', 'The y of mother # is $ now, and was %.'),\n"
	"\t('mother+', 'change', 'A row of mother has been put into the world from outside.', 'There is a new mother, #.'),\n"
	"\t('mother-', 'change', 'A row of mother has been taken out of the world from outside.', 'Mother # is gone.'),\n"
	"\t('jelly:x', 'change', 'The x of a row of jelly has been changed from outside.', 'The x of jelly # is $ now, and was %.'),\n"
	"\t('jelly:y', 'change', 'The y of a row of jelly has been changed from outside.', 'The y of jelly # is $ now, and was %.'),\n"
	"\t('jelly:next', 'change', 'The next of a row of jelly has been changed from outside.', 'The next of jelly # is $ now, and was %.'),\n"
	"\t('jelly+', 'change', 'A row of jelly has been put into the world from outside.', 'There is a new jelly, #.'),\n"
	"\t('jelly-', 'change', 'A row of jelly has been taken out of the world from outside.', 'Jelly # is gone.'),\n"
	"\t('crab:x', 'change', 'The x of a row of crab has been changed from outside.', 'The x of crab # is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('crab:y', 'change', 'The y of a row of crab has been changed from outside.', 'The y of crab # is $ now, and was %.'),\n"
	"\t('crab:next', 'change', 'The next of a row of crab has been changed from outside.', 'The next of crab # is $ now, and was %.'),\n"
	"\t('crab+', 'change', 'A row of crab has been put into the world from outside.', 'There is a new crab, #.'),\n"
	"\t('crab-', 'change', 'A row of crab has been taken out of the world from outside.', 'Crab # is gone.'),\n"
	"\t('calf:x', 'change', 'The x of a row of calf has been changed from outside.', 'The x of calf # is $ now, and was %.'),\n"
	"\t('calf:y', 'change', 'The y of a row of calf has been changed from outside.', 'The y of calf # is $ now, and was %.'),\n"
	"\t('calf:air', 'change', 'The air of a row of calf has been changed from outside.', 'The air of calf # is $ now, and was %.'),\n"
	"\t('calf:sink', 'change', 'The sink of a row of calf has been changed from outside.', 'The sink of calf # is $ now, and was %.'),\n"
	"\t('calf:eaten', 'change', 'The eaten of a row of calf has been changed from outside.', 'The eaten of calf # is $ now, and was %.'),\n"
	"\t('calf+', 'change', 'A row of calf has been put into the world from outside.', 'There is a new calf, #.'),\n"
	"\t('calf-', 'change', 'A row of calf has been taken out of the world from outside.', 'Calf # is gone.'),\n"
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
	"\t('adjust:breath', 'difficulty', 'The game adds something else to breath than it did, because of its log.', 'A calf has more air for each time that the game was gone back to: the game adds $ to breath now, and added % before.'),\n"
	"\t('adjust:fright', 'difficulty', 'The game adds something else to fright than it did, because of its log.', 'A nip costs a calf less for each nip of the last minute: the game adds $ to fright now, and added % before.');",
	"-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row\n"
	"-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What\n"
	"-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.\n"
	"CREATE TABLE event (\n"
	"\tseq INTEGER PRIMARY KEY, -- in this order\n"
	"\ttick INTEGER NOT NULL, -- in this tick\n"
	"\tactor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself\n"
	"\tkind TEXT NOT NULL CHECK (kind IN ('left', 'right', 'up', 'down', 'sting', 'bite', 'ate', 'welcome', 'reunite', 'nip', 'nipped', 'chase', 'krill.adrift', 'krill.eaten', 'mother.waiting', 'mother.together', 'jelly.rising', 'jelly.sinking', 'crab.resting', 'crab.snapping', 'crab.nipping', 'crab.gone', 'calf.swimming', 'calf.stung', 'calf.drowned', 'calf.home', 'air:x', 'air:y', 'air+', 'air-', 'wall:x', 'wall:y', 'wall+', 'wall-', 'krill:x', 'krill:y', 'krill+', 'krill-', 'mother:x', 'mother:y', 'mother+', 'mother-', 'jelly:x', 'jelly:y', 'jelly:next', 'jelly+', 'jelly-', 'crab:x', 'crab:y', 'crab:next', 'crab+', 'crab-', 'calf:x', 'calf:y', 'calf:air', 'calf:sink', 'calf:eaten', 'calf+', 'calf-', 'tune:sink_every', 'tune:breath', 'tune:drift_every', 'tune:hunger', 'tune:snap_every', 'tune:fright', 'tune:ease', 'tune:calm', 'box:x', 'box:y', 'box:w', 'box:h', 'adjust:breath', 'adjust:fright')),\n"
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
	"UNION ALL SELECT 2, 'strokes', (SELECT count(*) FROM event WHERE kind IN ('left', 'right', 'up', 'down') AND tick <= (SELECT tick FROM now)), 'Strokes that the calf has swum'\n"
	"UNION ALL SELECT 3, 'krill', (SELECT count(*) FROM event WHERE kind = 'krill.eaten' AND tick <= (SELECT tick FROM now)), 'Krill that the calf has eaten'\n"
	"UNION ALL SELECT 4, 'nips', (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now)), 'Times that a crab has nipped the calf'\n"
	"UNION ALL SELECT 5, 'crabs', (SELECT count(*) FROM event WHERE kind = 'crab.gone' AND tick <= (SELECT tick FROM now)), 'Crabs that the calf has chased off'\n"
	"UNION ALL SELECT 6, 'stings', (SELECT count(*) FROM event WHERE kind = 'calf.stung' AND tick <= (SELECT tick FROM now)), 'Times that a jellyfish has stung the calf'\n"
	"UNION ALL SELECT 7, 'back', (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)), 'Times that the game was gone back to, and played on from there';",
	"-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or\n"
	"-- takes from it. It looks at its log once in 20 ticks. `wants` is what the log says is to be added, which is no\n"
	"-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has\n"
	"-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.\n"
	"CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS\n"
	"SELECT 1, 'breath', 0, 300, 'A calf has more air for each time that the game was gone back to.',\n"
	"\tmax(0, min(300, (SELECT value FROM tunable WHERE name = 'ease') * (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)))),\n"
	"\tcoalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0),\n"
	"\t(SELECT value FROM tunable WHERE name = 'breath') + coalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0)\n"
	"UNION ALL SELECT 2, 'fright', -150, 0, 'A nip costs a calf less for each nip of the last minute.',\n"
	"\tmax(-150, min(0, 0 - (SELECT value FROM tunable WHERE name = 'calm') * (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now) AND tick > (SELECT tick FROM now) - 1200))),\n"
	"\tcoalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0),\n"
	"\t(SELECT value FROM tunable WHERE name = 'fright') + coalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0);",
	"-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to\n"
	"CREATE VIEW tuned (name, value, adds, comes_to) AS\n"
	"SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)\n"
	"FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;",
	"-- A calf is never in rock. So this has to be empty.\n"
	"CREATE VIEW broken_calf_in_rock AS\n"
	"SELECT mine.id AS calf, its.id AS wall\n"
	"FROM calf AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;",
	"-- Nor is a jellyfish. So this has to be empty.\n"
	"CREATE VIEW broken_jelly_in_rock AS\n"
	"SELECT mine.id AS jelly, its.id AS wall\n"
	"FROM jelly AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;",
	NULL
};

/* ---- the machines ---- */

static bool lagoon_some_1(const lagoon_world *w, const lagoon_jelly *mine)
{
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *that = &w->calf[i];
		if (that->state == LAGOON_CALF_SWIMMING && that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool lagoon_some_2(const lagoon_world *w, const lagoon_jelly *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y - 1) return true;
	}
	return false;
}

static bool lagoon_some_3(const lagoon_world *w, const lagoon_jelly *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y + 1) return true;
	}
	return false;
}

static bool lagoon_some_4(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->nair; i++) {
		const lagoon_air *that = &w->air[i];
		if (that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool lagoon_some_5(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y + 1) return true;
	}
	return false;
}

static bool lagoon_some_6(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->njelly; i++) {
		const lagoon_jelly *that = &w->jelly[i];
		if (that->x == mine->x && that->y == mine->y) return true;
	}
	return false;
}

static bool lagoon_some_7(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x - 1 && that->y == mine->y) return true;
	}
	return false;
}

static bool lagoon_some_8(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x + 1 && that->y == mine->y) return true;
	}
	return false;
}

static bool lagoon_some_9(const lagoon_world *w, const lagoon_calf *mine)
{
	for (int64_t i = 0; i < w->nwall; i++) {
		const lagoon_wall *that = &w->wall[i];
		if (that->x == mine->x && that->y == mine->y - 1) return true;
	}
	return false;
}

static void lagoon_apply(void *world, const slop_event *event, slop_out *out)
{
	lagoon_world *w = world;
	switch (event->kind) {
	case LAGOON_TICK:
		for (int64_t i = 0; i < w->njelly; i++) {
			lagoon_jelly *row = &w->jelly[i];
			const lagoon_jelly was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_JELLY_RISING && w->now >= mine->next && !lagoon_some_1(w, mine) && mine->y > 1 && !lagoon_some_2(w, mine)) {
				row->y = mine->y - 1;
				row->next = w->now + w->tune.drift_every;
				w->jelly_changed = true;
			} else if (mine->state == LAGOON_JELLY_RISING && w->now >= mine->next && !lagoon_some_1(w, mine)) {
				row->next = w->now + w->tune.drift_every;
				row->state = LAGOON_JELLY_SINKING;
				slop_became(out, LAGOON_BECAME_JELLY + LAGOON_JELLY_SINKING, mine->id);
				w->jelly_changed = true;
			} else if (mine->state == LAGOON_JELLY_SINKING && w->now >= mine->next && !lagoon_some_1(w, mine) && !lagoon_some_3(w, mine)) {
				row->y = mine->y + 1;
				row->next = w->now + w->tune.drift_every;
				w->jelly_changed = true;
			} else if (mine->state == LAGOON_JELLY_SINKING && w->now >= mine->next && !lagoon_some_1(w, mine)) {
				row->next = w->now + w->tune.drift_every;
				row->state = LAGOON_JELLY_RISING;
				slop_became(out, LAGOON_BECAME_JELLY + LAGOON_JELLY_RISING, mine->id);
				w->jelly_changed = true;
			}
		}
		for (int64_t i = 0; i < w->ncrab; i++) {
			lagoon_crab *row = &w->crab[i];
			const lagoon_crab was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CRAB_RESTING && w->now >= mine->next) {
				row->next = w->now + w->tune.snap_every;
				row->state = LAGOON_CRAB_SNAPPING;
				slop_became(out, LAGOON_BECAME_CRAB + LAGOON_CRAB_SNAPPING, mine->id);
				w->crab_changed = true;
			} else if ((mine->state == LAGOON_CRAB_SNAPPING || mine->state == LAGOON_CRAB_NIPPING) && w->now >= mine->next) {
				row->next = w->now + w->tune.snap_every;
				row->state = LAGOON_CRAB_RESTING;
				slop_became(out, LAGOON_BECAME_CRAB + LAGOON_CRAB_RESTING, mine->id);
				w->crab_changed = true;
			}
		}
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING && !lagoon_some_4(w, mine) && w->now - mine->air > w->tune.breath + w->adds.breath) {
				row->state = LAGOON_CALF_DROWNED;
				slop_became(out, LAGOON_BECAME_CALF + LAGOON_CALF_DROWNED, mine->id);
				w->calf_changed = true;
			} else if (mine->state == LAGOON_CALF_SWIMMING && w->now >= mine->sink && !lagoon_some_5(w, mine) && !lagoon_some_6(w, mine)) {
				row->y = mine->y + 1;
				row->sink = w->now + w->tune.sink_every;
				row->air = lagoon_some_4(w, mine) ? w->now : mine->air;
				w->calf_changed = true;
			} else if (mine->state == LAGOON_CALF_SWIMMING && lagoon_some_4(w, mine)) {
				row->air = w->now;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_LEFT:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING && !lagoon_some_7(w, mine)) {
				row->x = mine->x - 1;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_RIGHT:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING && !lagoon_some_8(w, mine)) {
				row->x = mine->x + 1;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_UP:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING && mine->y > 0 && !lagoon_some_9(w, mine)) {
				row->y = mine->y - 1;
				row->sink = w->now + w->tune.sink_every;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_DOWN:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING && !lagoon_some_5(w, mine)) {
				row->y = mine->y + 1;
				row->sink = w->now + w->tune.sink_every;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_STING:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING) {
				row->state = LAGOON_CALF_STUNG;
				slop_became(out, LAGOON_BECAME_CALF + LAGOON_CALF_STUNG, mine->id);
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_BITE:
		for (int64_t i = 0; i < w->nkrill; i++) {
			lagoon_krill *row = &w->krill[i];
			const lagoon_krill was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_KRILL_ADRIFT) {
				row->state = LAGOON_KRILL_EATEN;
				slop_became(out, LAGOON_BECAME_KRILL + LAGOON_KRILL_EATEN, mine->id);
				w->krill_changed = true;
			}
		}
		break;
	case LAGOON_ATE:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING) {
				row->eaten = mine->eaten + 1;
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_WELCOME:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING) {
				row->state = LAGOON_CALF_HOME;
				slop_became(out, LAGOON_BECAME_CALF + LAGOON_CALF_HOME, mine->id);
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_REUNITE:
		for (int64_t i = 0; i < w->nmother; i++) {
			lagoon_mother *row = &w->mother[i];
			const lagoon_mother was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_MOTHER_WAITING) {
				row->state = LAGOON_MOTHER_TOGETHER;
				slop_became(out, LAGOON_BECAME_MOTHER + LAGOON_MOTHER_TOGETHER, mine->id);
				w->mother_changed = true;
			}
		}
		break;
	case LAGOON_NIP:
		for (int64_t i = 0; i < w->ncalf; i++) {
			lagoon_calf *row = &w->calf[i];
			const lagoon_calf was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CALF_SWIMMING) {
				row->air = mine->air - (w->tune.fright + w->adds.fright);
				w->calf_changed = true;
			}
		}
		break;
	case LAGOON_NIPPED:
		for (int64_t i = 0; i < w->ncrab; i++) {
			lagoon_crab *row = &w->crab[i];
			const lagoon_crab was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CRAB_SNAPPING) {
				row->state = LAGOON_CRAB_NIPPING;
				slop_became(out, LAGOON_BECAME_CRAB + LAGOON_CRAB_NIPPING, mine->id);
				w->crab_changed = true;
			}
		}
		break;
	case LAGOON_CHASE:
		for (int64_t i = 0; i < w->ncrab; i++) {
			lagoon_crab *row = &w->crab[i];
			const lagoon_crab was = *row, *mine = &was;
			if (event->entity && event->entity != mine->id) continue;
			if (mine->state == LAGOON_CRAB_RESTING) {
				row->state = LAGOON_CRAB_GONE;
				slop_became(out, LAGOON_BECAME_CRAB + LAGOON_CRAB_GONE, mine->id);
				w->crab_changed = true;
			}
		}
		break;
	default:
		break;
	}
}

static void lagoon_rules(void *world, slop_out *out)
{
	const lagoon_world *w = world;
	/* sting: A jellyfish gets to a calf. */
	for (int64_t i = 0; i < w->njelly; i++) {
		const lagoon_jelly *mine = &w->jelly[i];
		for (int64_t j = 0; j < w->ncalf; j++) {
			const lagoon_calf *its = &w->calf[j];
			if (its->state == LAGOON_CALF_SWIMMING && slop_touch(&w->box[LAGOON_BOX_JELLY_HIT + mine->state], mine->x, mine->y, &w->box[LAGOON_BOX_CALF_HURT + its->state], its->x, its->y, LAGOON_CELL)) {
				slop_emit(out, LAGOON_STING, its->id, 0, 0);
			}
		}
	}
	/* eat: A calf gets to krill. */
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		for (int64_t j = 0; j < w->nkrill; j++) {
			const lagoon_krill *its = &w->krill[j];
			if (mine->state == LAGOON_CALF_SWIMMING && its->state == LAGOON_KRILL_ADRIFT && slop_touch(&w->box[LAGOON_BOX_CALF_HIT + mine->state], mine->x, mine->y, &w->box[LAGOON_BOX_KRILL_HURT + its->state], its->x, its->y, LAGOON_CELL)) {
				slop_emit(out, LAGOON_BITE, its->id, 0, 0);
				slop_emit(out, LAGOON_ATE, mine->id, 0, 0);
			}
		}
	}
	/* welcome: A calf that has eaten enough gets to its mother. */
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		for (int64_t j = 0; j < w->nmother; j++) {
			const lagoon_mother *its = &w->mother[j];
			if (mine->state == LAGOON_CALF_SWIMMING && its->state == LAGOON_MOTHER_WAITING && mine->eaten >= w->tune.hunger && slop_touch(&w->box[LAGOON_BOX_CALF_HIT + mine->state], mine->x, mine->y, &w->box[LAGOON_BOX_MOTHER_HURT + its->state], its->x, its->y, LAGOON_CELL)) {
				slop_emit(out, LAGOON_WELCOME, mine->id, 0, 0);
				slop_emit(out, LAGOON_REUNITE, its->id, 0, 0);
			}
		}
	}
	/* nip: A crab gets to a calf. */
	for (int64_t i = 0; i < w->ncrab; i++) {
		const lagoon_crab *mine = &w->crab[i];
		for (int64_t j = 0; j < w->ncalf; j++) {
			const lagoon_calf *its = &w->calf[j];
			if (mine->state == LAGOON_CRAB_SNAPPING && its->state == LAGOON_CALF_SWIMMING && slop_touch(&w->box[LAGOON_BOX_CRAB_HIT + mine->state], mine->x, mine->y, &w->box[LAGOON_BOX_CALF_HURT + its->state], its->x, its->y, LAGOON_CELL)) {
				slop_emit(out, LAGOON_NIP, its->id, 0, 0);
				slop_emit(out, LAGOON_NIPPED, mine->id, 0, 0);
			}
		}
	}
	/* chase: A calf gets to a crab. */
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		for (int64_t j = 0; j < w->ncrab; j++) {
			const lagoon_crab *its = &w->crab[j];
			if (mine->state == LAGOON_CALF_SWIMMING && its->state == LAGOON_CRAB_RESTING && slop_touch(&w->box[LAGOON_BOX_CALF_HIT + mine->state], mine->x, mine->y, &w->box[LAGOON_BOX_CRAB_HURT + its->state], its->x, its->y, LAGOON_CELL)) {
				slop_emit(out, LAGOON_CHASE, its->id, 0, 0);
			}
		}
	}
}

static const char *lagoon_broken(const void *world)
{
	const lagoon_world *w = world;
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		if (!(mine->eaten >= 0)) return "calf.eaten";
	}
	/* calf_in_rock: A calf is never in rock. */
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		for (int64_t j = 0; j < w->nwall; j++) {
			const lagoon_wall *its = &w->wall[j];
			if (mine->x == its->x && mine->y == its->y) return "calf_in_rock";
		}
	}
	/* jelly_in_rock: Nor is a jellyfish. */
	for (int64_t i = 0; i < w->njelly; i++) {
		const lagoon_jelly *mine = &w->jelly[i];
		for (int64_t j = 0; j < w->nwall; j++) {
			const lagoon_wall *its = &w->wall[j];
			if (mine->x == its->x && mine->y == its->y) return "jelly_in_rock";
		}
	}
	return NULL;
}

static int lagoon_outcome(const void *world)
{
	const lagoon_world *w = world;
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		if (mine->state == LAGOON_CALF_HOME) return 1;
	}
	for (int64_t i = 0; i < w->ncalf; i++) {
		const lagoon_calf *mine = &w->calf[i];
		if (mine->state == LAGOON_CALF_STUNG || mine->state == LAGOON_CALF_DROWNED) return 2;
	}
	return 0;
}

static void lagoon_status(const void *world, char *line, size_t size)
{
	const lagoon_world *w = world;
	const lagoon_calf *mine = w->calf;
	if (!w->ncalf) {
		if (size) line[0] = 0;
		return;
	}
	snprintf(line, size, "air %lld  krill %lld", (long long)((w->tune.breath + w->adds.breath - (w->now - mine->air)) / 20), (long long)(mine->eaten));
}

/* ---- what it counts of its log ---- */

static const slop_count lagoon_counts[] = {
	{ "ticks", "Ticks that the game has been played for",
	  "SELECT ?1" },
	{ "strokes", "Strokes that the calf has swum",
	  "SELECT (SELECT count(*) FROM event WHERE kind IN ('left', 'right', 'up', 'down') AND seq <= ?2)" },
	{ "krill", "Krill that the calf has eaten",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'krill.eaten' AND seq <= ?2)" },
	{ "nips", "Times that a crab has nipped the calf",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'nip' AND seq <= ?2)" },
	{ "crabs", "Crabs that the calf has chased off",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'crab.gone' AND seq <= ?2)" },
	{ "stings", "Times that a jellyfish has stung the calf",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'calf.stung' AND seq <= ?2)" },
	{ "back", "Times that the game was gone back to, and played on from there",
	  "SELECT (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= ?1)" }
};

/* ---- how hard it is, as far as that follows from the log ---- */

static const int lagoon_breath_takes[] = { 6 }; /* ease */

static const int lagoon_fright_takes[] = { 7 }; /* calm */

static const slop_adjustment lagoon_adjustments[] = {
	{ 1, offsetof(lagoon_world, adds.breath), LAGOON_ADJUSTS + 0, 0, 300,
	  "SELECT ?2 * (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= ?1)",
	  1, lagoon_breath_takes },
	{ 5, offsetof(lagoon_world, adds.fright), LAGOON_ADJUSTS + 1, -150, 0,
	  "SELECT 0 - ?2 * (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= ?1 AND tick > ?1 - 1200)",
	  1, lagoon_fright_takes }
};

const slop_game lagoon_game = {
	"lagoon", "Lagoon", "A gray whale calf has to eat, to breathe, and to find its mother.",
	20,
	24, 12, 16,
	lagoon_sql,
	"bb95e4a168460109",
	LAGOON_KINDS, lagoon_kinds,
	12, lagoon_keys,
	8, lagoon_tables, 7,
	8, lagoon_tunables,
	7, lagoon_counts,
	20, 2, lagoon_adjustments,
	2, lagoon_outcomes,
	sizeof(lagoon_world),
	lagoon_apply, lagoon_rules, lagoon_broken, lagoon_outcome, lagoon_status
};

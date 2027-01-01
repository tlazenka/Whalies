/*
 * Snow Nose -- its tables, its world as it begins, and its machines (see snow_nose.h).
 *
 * SlopBlaster's schema wrote this from games/snow-nose/SnowNose.scala.  To change it, change that, and run
 * "make gen".
 */
#include "snow_nose.h"

/* ---- the tables, and where a world has their rows ---- */

static const char *const snow_nose_plant_states[] = { "plain", "marked" };
static const slop_column snow_nose_plant_columns[] = {
	{ "state", offsetof(snow_nose_plant, state), snow_nose_plant_states, 2 },
	{ "x", offsetof(snow_nose_plant, x), NULL, 0 },
	{ "y", offsetof(snow_nose_plant, y), NULL, 0 }
};

static const char *const snow_nose_door_states[] = { "shut", "open" };
static const slop_column snow_nose_door_columns[] = {
	{ "state", offsetof(snow_nose_door, state), snow_nose_door_states, 2 },
	{ "x", offsetof(snow_nose_door, x), NULL, 0 },
	{ "y", offsetof(snow_nose_door, y), NULL, 0 }
};

static const char *const snow_nose_toy_states[] = { "aboard", "afloat" };
static const slop_column snow_nose_toy_columns[] = {
	{ "state", offsetof(snow_nose_toy, state), snow_nose_toy_states, 2 },
	{ "x", offsetof(snow_nose_toy, x), NULL, 0 },
	{ "y", offsetof(snow_nose_toy, y), NULL, 0 },
	{ "across", offsetof(snow_nose_toy, across), NULL, 0 },
	{ "down", offsetof(snow_nose_toy, down), NULL, 0 }
};

static const char *const snow_nose_visitor_states[] = { "away", "there" };
static const slop_column snow_nose_visitor_columns[] = {
	{ "state", offsetof(snow_nose_visitor, state), snow_nose_visitor_states, 2 },
	{ "x", offsetof(snow_nose_visitor, x), NULL, 0 },
	{ "y", offsetof(snow_nose_visitor, y), NULL, 0 }
};

static const char *const snow_nose_player_states[] = { "island", "north_of_island", "west_of_island", "east_of_island", "west_bank", "north_bank", "east_bank", "inside" };
static const slop_column snow_nose_player_columns[] = {
	{ "state", offsetof(snow_nose_player, state), snow_nose_player_states, 8 },
	{ "x", offsetof(snow_nose_player, x), NULL, 0 },
	{ "y", offsetof(snow_nose_player, y), NULL, 0 },
	{ "across", offsetof(snow_nose_player, across), NULL, 0 },
	{ "down", offsetof(snow_nose_player, down), NULL, 0 },
	{ "height", offsetof(snow_nose_player, height), NULL, 0 },
	{ "face", offsetof(snow_nose_player, face), NULL, 0 },
	{ "wet", offsetof(snow_nose_player, wet), NULL, 0 }
};

static const slop_table snow_nose_tables[] = {
	{ "plant", sizeof(snow_nose_plant), offsetof(snow_nose_world, plant), offsetof(snow_nose_world, nplant), offsetof(snow_nose_world, plant_changed),
	  3, snow_nose_plant_columns, 1, 2, 0, "pP", 0, -1, -1, -1 },
	{ "door", sizeof(snow_nose_door), offsetof(snow_nose_world, door), offsetof(snow_nose_world, ndoor), offsetof(snow_nose_world, door_changed),
	  3, snow_nose_door_columns, 1, 2, 0, "Dd", 0, -1, -1, -1 },
	{ "toy", sizeof(snow_nose_toy), offsetof(snow_nose_world, toy), offsetof(snow_nose_world, ntoy), offsetof(snow_nose_world, toy_changed),
	  5, snow_nose_toy_columns, 1, 2, 0, " o", 0, -1, -1, -1 },
	{ "visitor", sizeof(snow_nose_visitor), offsetof(snow_nose_world, visitor), offsetof(snow_nose_world, nvisitor), offsetof(snow_nose_world, visitor_changed),
	  3, snow_nose_visitor_columns, 1, 2, 0, " V", 0, -1, -1, -1 },
	{ "player", sizeof(snow_nose_player), offsetof(snow_nose_world, player), offsetof(snow_nose_world, nplayer), offsetof(snow_nose_world, player_changed),
	  8, snow_nose_player_columns, 1, 2, 0, "@@@@@@@ ", 0, -1, -1, -1 }
};

static const slop_tunable snow_nose_tunables[] = {
	{ NULL, 0 }
};

/* ---- the lines of the log, the keys, and how it can end ---- */

static const slop_kind snow_nose_kinds[] = {
	{ "tick", SLOP_CLOCK, "" },
	{ "start", SLOP_INPUT, "" },
	{ "look", SLOP_INPUT, "" },
	{ "inventory", SLOP_INPUT, "" },
	{ "north", SLOP_INPUT, "" },
	{ "east", SLOP_INPUT, "" },
	{ "south", SLOP_INPUT, "" },
	{ "west", SLOP_INPUT, "" },
	{ "take", SLOP_INPUT, "" },
	{ "stand", SLOP_INPUT, "" },
	{ "mark", SLOP_INPUT, "" },
	{ "call", SLOP_INPUT, "" },
	{ "wait", SLOP_INPUT, "" },
	{ "tells", SLOP_GAME, "" },
	{ "stops", SLOP_GAME, "" },
	{ "plant.plain", SLOP_STATE, "" },
	{ "plant.marked", SLOP_STATE, "Plant # is marked." },
	{ "door.shut", SLOP_STATE, "" },
	{ "door.open", SLOP_STATE, "The door is open." },
	{ "toy.aboard", SLOP_STATE, "The toy is on Whaley's back." },
	{ "toy.afloat", SLOP_STATE, "The toy is in the water." },
	{ "visitor.away", SLOP_STATE, "" },
	{ "visitor.there", SLOP_STATE, "A visitor is at the door." },
	{ "player.island", SLOP_STATE, "Whaley is on the island." },
	{ "player.north_of_island", SLOP_STATE, "Whaley is in the water north of the island." },
	{ "player.west_of_island", SLOP_STATE, "Whaley is in the water west of the island." },
	{ "player.east_of_island", SLOP_STATE, "Whaley is in the water east of the island." },
	{ "player.west_bank", SLOP_STATE, "Whaley is on the west bank." },
	{ "player.north_bank", SLOP_STATE, "Whaley is on the north bank." },
	{ "player.east_bank", SLOP_STATE, "Whaley is on the east bank." },
	{ "player.inside", SLOP_STATE, "Whaley is in the house." },
	{ "plant:x", SLOP_CHANGE, "The x of plant # is $ now, and was %." },
	{ "plant:y", SLOP_CHANGE, "The y of plant # is $ now, and was %." },
	{ "plant+", SLOP_CHANGE, "There is a new plant, #." },
	{ "plant-", SLOP_CHANGE, "Plant # is gone." },
	{ "door:x", SLOP_CHANGE, "The x of door # is $ now, and was %." },
	{ "door:y", SLOP_CHANGE, "The y of door # is $ now, and was %." },
	{ "door+", SLOP_CHANGE, "There is a new door, #." },
	{ "door-", SLOP_CHANGE, "Door # is gone." },
	{ "toy:x", SLOP_CHANGE, "The x of toy # is $ now, and was %." },
	{ "toy:y", SLOP_CHANGE, "The y of toy # is $ now, and was %." },
	{ "toy:across", SLOP_CHANGE, "The across of toy # is $ now, and was %." },
	{ "toy:down", SLOP_CHANGE, "The down of toy # is $ now, and was %." },
	{ "toy+", SLOP_CHANGE, "There is a new toy, #." },
	{ "toy-", SLOP_CHANGE, "Toy # is gone." },
	{ "visitor:x", SLOP_CHANGE, "The x of visitor # is $ now, and was %." },
	{ "visitor:y", SLOP_CHANGE, "The y of visitor # is $ now, and was %." },
	{ "visitor+", SLOP_CHANGE, "There is a new visitor, #." },
	{ "visitor-", SLOP_CHANGE, "Visitor # is gone." },
	{ "player:x", SLOP_CHANGE, "The x of player # is $ now, and was %." },
	{ "player:y", SLOP_CHANGE, "The y of player # is $ now, and was %." },
	{ "player:across", SLOP_CHANGE, "The across of player # is $ now, and was %." },
	{ "player:down", SLOP_CHANGE, "The down of player # is $ now, and was %." },
	{ "player:height", SLOP_CHANGE, "The height of player # is $ now, and was %." },
	{ "player:face", SLOP_CHANGE, "The face of player # is $ now, and was %." },
	{ "player:wet", SLOP_CHANGE, "The wet of player # is $ now, and was %." },
	{ "player+", SLOP_CHANGE, "There is a new player, #." },
	{ "player-", SLOP_CHANGE, "Player # is gone." }
};

static const slop_key snow_nose_keys[] = {
	{ NULL, 0 }
};

static const slop_outcome snow_nose_outcomes[] = {
	{ "home", "Whaley is in the house." }
};

/* ---- snow_nose.sql, a statement each ---- */

static const char *const snow_nose_sql[] = {
	"-- Snow Nose: Whaley is on an island in a pond, with a toy on his back. Across the water is a door.\n"
	"--\n"
	"-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from\n"
	"-- games/snow-nose/SnowNose.scala: to change it, change that, and run \"make gen\". It takes SQLite 3.25 or later.",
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
	"-- A plant. 1 is beside the door, to its west, 2 to its east, and 3 is on the island\n"
	"CREATE TABLE plant (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'plain' CHECK (state IN ('plain', 'marked')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO plant (id, state, x, y) VALUES\n"
	"\t(1, 'plain', 8, 1),\n"
	"\t(2, 'plain', 13, 1),\n"
	"\t(3, 'plain', 12, 16);",
	"-- The door of the house, in the wall to the north\n"
	"CREATE TABLE door (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'shut' CHECK (state IN ('shut', 'open')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO door (id, state, x, y) VALUES\n"
	"\t(1, 'shut', 10, 1);",
	"-- Whaley's toy. It floats, and where it lies in the water it can be stood on\n"
	"CREATE TABLE toy (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'aboard' CHECK (state IN ('aboard', 'afloat')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tacross INTEGER NOT NULL DEFAULT 8 CHECK (typeof(across) = 'integer' AND (across >= 0 AND across < 16)), -- and so many parts further to the right, from the left edge of that cell\n"
	"\tdown INTEGER NOT NULL DEFAULT 8 CHECK (typeof(down) = 'integer' AND (down >= 0 AND down < 16)) -- and so many parts further down, from its top edge\n"
	");",
	"INSERT INTO toy (id, state, x, y, across, down) VALUES\n"
	"\t(1, 'aboard', 9, 14, 8, 8);",
	"-- Who comes after Whaley, unless both plants beside the door are marked\n"
	"CREATE TABLE visitor (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'away' CHECK (state IN ('away', 'there')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top\n"
	");",
	"INSERT INTO visitor (id, state, x, y) VALUES\n"
	"\t(1, 'away', 11, 18);",
	"-- Whaley, whom somebody plays\n"
	"CREATE TABLE player (\n"
	"\tid INTEGER PRIMARY KEY,\n"
	"\tstate TEXT NOT NULL DEFAULT 'island' CHECK (state IN ('island', 'north_of_island', 'west_of_island', 'east_of_island', 'west_bank', 'north_bank', 'east_bank', 'inside')),\n"
	"\tx INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left\n"
	"\ty INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top\n"
	"\tacross INTEGER NOT NULL DEFAULT 8 CHECK (typeof(across) = 'integer' AND (across >= 0 AND across < 16)), -- and so many parts further to the right, from the left edge of that cell\n"
	"\tdown INTEGER NOT NULL DEFAULT 8 CHECK (typeof(down) = 'integer' AND (down >= 0 AND down < 16)), -- and so many parts further down, from its top edge\n"
	"\theight INTEGER NOT NULL DEFAULT 16 CHECK (typeof(height) = 'integer' AND (height >= 0 AND height < 64)), -- how high he stands, in parts: 0 in the water, 16 on the island or on the toy, 32 on a bank\n"
	"\tface INTEGER NOT NULL DEFAULT 0 CHECK (typeof(face) = 'integer' AND (face >= 0 AND face < 4)), -- which way he looks: 0 north, 1 east, 2 south, 3 west\n"
	"\twet INTEGER NOT NULL DEFAULT 0 CHECK (typeof(wet) = 'integer' AND (wet >= 0 AND wet < 2)) -- 1 if he has been in the water with the toy on his back, and shakes himself when he is out of it\n"
	");",
	"INSERT INTO player (id, state, x, y, across, down, height, face, wet) VALUES\n"
	"\t(1, 'island', 9, 14, 8, 8, 16, 0, 0);",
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
	"\t('start', 'input', 'The game begins.', ''),\n"
	"\t('look', 'input', 'Whaley looks around.', ''),\n"
	"\t('inventory', 'input', 'What does Whaley carry?', ''),\n"
	"\t('north', 'input', 'Whaley goes north.', ''),\n"
	"\t('east', 'input', 'Whaley goes east.', ''),\n"
	"\t('south', 'input', 'Whaley goes south.', ''),\n"
	"\t('west', 'input', 'Whaley goes west.', ''),\n"
	"\t('take', 'input', 'Whaley takes the toy.', ''),\n"
	"\t('stand', 'input', 'Whaley stands on the toy.', ''),\n"
	"\t('mark', 'input', 'Whaley marks this plant, or the one that is there if none is named.', ''),\n"
	"\t('call', 'input', 'Whaley calls.', ''),\n"
	"\t('wait', 'input', 'Time passes.', ''),\n"
	"\t('tells', 'game', 'The story tells the text with this number.', ''),\n"
	"\t('stops', 'game', 'The story stops in the middle of a turn: which exception that is, and in which line of it.', ''),\n"
	"\t('plant.plain', 'state', '', ''),\n"
	"\t('plant.marked', 'state', '', 'Plant # is marked.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('door.shut', 'state', '', ''),\n"
	"\t('door.open', 'state', '', 'The door is open.'),\n"
	"\t('toy.aboard', 'state', '', 'The toy is on Whaley''s back.'),\n"
	"\t('toy.afloat', 'state', '', 'The toy is in the water.'),\n"
	"\t('visitor.away', 'state', '', ''),\n"
	"\t('visitor.there', 'state', '', 'A visitor is at the door.'),\n"
	"\t('player.island', 'state', '', 'Whaley is on the island.'),\n"
	"\t('player.north_of_island', 'state', '', 'Whaley is in the water north of the island.'),\n"
	"\t('player.west_of_island', 'state', '', 'Whaley is in the water west of the island.'),\n"
	"\t('player.east_of_island', 'state', '', 'Whaley is in the water east of the island.'),\n"
	"\t('player.west_bank', 'state', '', 'Whaley is on the west bank.'),\n"
	"\t('player.north_bank', 'state', '', 'Whaley is on the north bank.'),\n"
	"\t('player.east_bank', 'state', '', 'Whaley is on the east bank.'),\n"
	"\t('player.inside', 'state', '', 'Whaley is in the house.'),\n"
	"\t('plant:x', 'change', 'The x of a row of plant has been changed from outside.', 'The x of plant # is $ now, and was %.'),\n"
	"\t('plant:y', 'change', 'The y of a row of plant has been changed from outside.', 'The y of plant # is $ now, and was %.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('plant+', 'change', 'A row of plant has been put into the world from outside.', 'There is a new plant, #.'),\n"
	"\t('plant-', 'change', 'A row of plant has been taken out of the world from outside.', 'Plant # is gone.'),\n"
	"\t('door:x', 'change', 'The x of a row of door has been changed from outside.', 'The x of door # is $ now, and was %.'),\n"
	"\t('door:y', 'change', 'The y of a row of door has been changed from outside.', 'The y of door # is $ now, and was %.'),\n"
	"\t('door+', 'change', 'A row of door has been put into the world from outside.', 'There is a new door, #.'),\n"
	"\t('door-', 'change', 'A row of door has been taken out of the world from outside.', 'Door # is gone.'),\n"
	"\t('toy:x', 'change', 'The x of a row of toy has been changed from outside.', 'The x of toy # is $ now, and was %.'),\n"
	"\t('toy:y', 'change', 'The y of a row of toy has been changed from outside.', 'The y of toy # is $ now, and was %.'),\n"
	"\t('toy:across', 'change', 'The across of a row of toy has been changed from outside.', 'The across of toy # is $ now, and was %.'),\n"
	"\t('toy:down', 'change', 'The down of a row of toy has been changed from outside.', 'The down of toy # is $ now, and was %.'),\n"
	"\t('toy+', 'change', 'A row of toy has been put into the world from outside.', 'There is a new toy, #.'),\n"
	"\t('toy-', 'change', 'A row of toy has been taken out of the world from outside.', 'Toy # is gone.'),\n"
	"\t('visitor:x', 'change', 'The x of a row of visitor has been changed from outside.', 'The x of visitor # is $ now, and was %.'),\n"
	"\t('visitor:y', 'change', 'The y of a row of visitor has been changed from outside.', 'The y of visitor # is $ now, and was %.'),\n"
	"\t('visitor+', 'change', 'A row of visitor has been put into the world from outside.', 'There is a new visitor, #.'),\n"
	"\t('visitor-', 'change', 'A row of visitor has been taken out of the world from outside.', 'Visitor # is gone.');",
	"INSERT INTO kind (name, source, says, story) VALUES\n"
	"\t('player:x', 'change', 'The x of a row of player has been changed from outside.', 'The x of player # is $ now, and was %.'),\n"
	"\t('player:y', 'change', 'The y of a row of player has been changed from outside.', 'The y of player # is $ now, and was %.'),\n"
	"\t('player:across', 'change', 'The across of a row of player has been changed from outside.', 'The across of player # is $ now, and was %.'),\n"
	"\t('player:down', 'change', 'The down of a row of player has been changed from outside.', 'The down of player # is $ now, and was %.'),\n"
	"\t('player:height', 'change', 'The height of a row of player has been changed from outside.', 'The height of player # is $ now, and was %.'),\n"
	"\t('player:face', 'change', 'The face of a row of player has been changed from outside.', 'The face of player # is $ now, and was %.'),\n"
	"\t('player:wet', 'change', 'The wet of a row of player has been changed from outside.', 'The wet of player # is $ now, and was %.'),\n"
	"\t('player+', 'change', 'A row of player has been put into the world from outside.', 'There is a new player, #.'),\n"
	"\t('player-', 'change', 'A row of player has been taken out of the world from outside.', 'Player # is gone.');",
	"-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row\n"
	"-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What\n"
	"-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.\n"
	"CREATE TABLE event (\n"
	"\tseq INTEGER PRIMARY KEY, -- in this order\n"
	"\ttick INTEGER NOT NULL, -- in this tick\n"
	"\tactor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself\n"
	"\tkind TEXT NOT NULL CHECK (kind IN ('start', 'look', 'inventory', 'north', 'east', 'south', 'west', 'take', 'stand', 'mark', 'call', 'wait', 'tells', 'stops', 'plant.plain', 'plant.marked', 'door.shut', 'door.open', 'toy.aboard', 'toy.afloat', 'visitor.away', 'visitor.there', 'player.island', 'player.north_of_island', 'player.west_of_island', 'player.east_of_island', 'player.west_bank', 'player.north_bank', 'player.east_bank', 'player.inside', 'plant:x', 'plant:y', 'plant+', 'plant-', 'door:x', 'door:y', 'door+', 'door-', 'toy:x', 'toy:y', 'toy:across', 'toy:down', 'toy+', 'toy-', 'visitor:x', 'visitor:y', 'visitor+', 'visitor-', 'player:x', 'player:y', 'player:across', 'player:down', 'player:height', 'player:face', 'player:wet', 'player+', 'player-')),\n"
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
	"SELECT event.seq, event.tick, printf('%d:%02d', event.tick / 60, event.tick / 1 % 60) AS time,\n"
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
	"SELECT 1, 'turns', (SELECT tick FROM now), 'Turns that have been played'\n"
	"UNION ALL SELECT 2, 'shakes', (SELECT count(*) FROM event WHERE kind = 'toy.afloat' AND tick <= (SELECT tick FROM now)), 'Times that the toy has come off Whaley''s back'\n"
	"UNION ALL SELECT 3, 'marks', (SELECT count(*) FROM event WHERE kind = 'plant.marked' AND tick <= (SELECT tick FROM now)), 'Plants that are marked'\n"
	"UNION ALL SELECT 4, 'calls', (SELECT count(*) FROM event WHERE kind = 'call' AND tick <= (SELECT tick FROM now)), 'Times that Whaley has called'\n"
	"UNION ALL SELECT 5, 'visits', (SELECT count(*) FROM event WHERE kind = 'visitor.there' AND tick <= (SELECT tick FROM now)), 'Times that a visitor has come'\n"
	"UNION ALL SELECT 6, 'back', (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)), 'Times that the game was gone back to, and played on from there';",
	"-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or\n"
	"-- takes from it. It looks at its log once in 0 ticks. `wants` is what the log says is to be added, which is no\n"
	"-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has\n"
	"-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.\n"
	"CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS\n"
	"SELECT 0, '', 0, 0, '', 0, 0, 0 WHERE 0;",
	"-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to\n"
	"CREATE VIEW tuned (name, value, adds, comes_to) AS\n"
	"SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)\n"
	"FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;",
	NULL
};

/* ---- the machines ---- */

/* snow_nose_turn plays it, and somebody has written that. */

static void snow_nose_rules(void *world, slop_out *out)
{
	const snow_nose_world *w = world;
	(void)w;
	(void)out;
}

static const char *snow_nose_broken(const void *world)
{
	const snow_nose_world *w = world;
	for (int64_t i = 0; i < w->ntoy; i++) {
		const snow_nose_toy *mine = &w->toy[i];
		if (!(mine->across >= 0 && mine->across < 16)) return "toy.across";
		if (!(mine->down >= 0 && mine->down < 16)) return "toy.down";
	}
	for (int64_t i = 0; i < w->nplayer; i++) {
		const snow_nose_player *mine = &w->player[i];
		if (!(mine->across >= 0 && mine->across < 16)) return "player.across";
		if (!(mine->down >= 0 && mine->down < 16)) return "player.down";
		if (!(mine->height >= 0 && mine->height < 64)) return "player.height";
		if (!(mine->face >= 0 && mine->face < 4)) return "player.face";
		if (!(mine->wet >= 0 && mine->wet < 2)) return "player.wet";
	}
	return NULL;
}

static int snow_nose_outcome(const void *world)
{
	const snow_nose_world *w = world;
	for (int64_t i = 0; i < w->nplayer; i++) {
		const snow_nose_player *mine = &w->player[i];
		if (mine->state == SNOW_NOSE_PLAYER_INSIDE) return 1;
	}
	return 0;
}

static void snow_nose_status(const void *world, char *line, size_t size)
{
	const snow_nose_world *w = world;
	const snow_nose_player *mine = w->player;
	if (!w->nplayer) {
		if (size) line[0] = 0;
		return;
	}
	snprintf(line, size, "x %lld  y %lld  height %lld", (long long)(mine->x), (long long)(mine->y), (long long)(mine->height));
}

/* ---- what it counts of its log ---- */

static const slop_count snow_nose_counts[] = {
	{ "turns", "Turns that have been played",
	  "SELECT ?1" },
	{ "shakes", "Times that the toy has come off Whaley's back",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'toy.afloat' AND seq <= ?2)" },
	{ "marks", "Plants that are marked",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'plant.marked' AND seq <= ?2)" },
	{ "calls", "Times that Whaley has called",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'call' AND seq <= ?2)" },
	{ "visits", "Times that a visitor has come",
	  "SELECT (SELECT count(*) FROM event WHERE kind = 'visitor.there' AND seq <= ?2)" },
	{ "back", "Times that the game was gone back to, and played on from there",
	  "SELECT (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= ?1)" }
};

/* ---- how hard it is, as far as that follows from the log ---- */

static const slop_adjustment snow_nose_adjustments[] = {
	{ 0, 0, 0, 0, 0, NULL, 0, NULL }
};

const slop_game snow_nose_game = {
	"snow_nose", "Snow Nose", "Whaley is on an island in a pond, with a toy on his back. Across the water is a door.",
	1,
	24, 20, 16,
	snow_nose_sql,
	"49d0fd759044aeee",
	SNOW_NOSE_KINDS, snow_nose_kinds,
	0, snow_nose_keys,
	5, snow_nose_tables, -1,
	0, snow_nose_tunables,
	6, snow_nose_counts,
	0, 0, snow_nose_adjustments,
	1, snow_nose_outcomes,
	sizeof(snow_nose_world),
	snow_nose_turn, snow_nose_rules, snow_nose_broken, snow_nose_outcome, snow_nose_status
};

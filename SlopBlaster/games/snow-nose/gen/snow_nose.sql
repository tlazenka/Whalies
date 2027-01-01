-- Snow Nose: Whaley is on an island in a pond, with a toy on his back. Across the water is a door.
--
-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from
-- games/snow-nose/SnowNose.scala: to change it, change that, and run "make gen". It takes SQLite 3.25 or later.

-- What this file is: of which game, of which version of it, and how many ticks have been played
CREATE TABLE meta (
	key TEXT PRIMARY KEY,
	value TEXT NOT NULL
) WITHOUT ROWID;

-- What can be tuned. The game takes up a change of a value while it runs, and writes it into the log.
CREATE TABLE tunable (
	name TEXT PRIMARY KEY,
	value INTEGER NOT NULL CHECK (typeof(value) = 'integer'),
	says TEXT NOT NULL
) WITHOUT ROWID;

-- What can be tuned is what the game knows: a value can be changed, and nothing else about them
CREATE TRIGGER tunable_stays BEFORE UPDATE OF name ON tunable
BEGIN
	SELECT RAISE(ABORT, 'what can be tuned keeps its name: its value is what can be changed');
END;

CREATE TRIGGER tunable_no_more BEFORE INSERT ON tunable
BEGIN
	SELECT RAISE(ABORT, 'what can be tuned is what the game knows: there is no making more of it');
END;

CREATE TRIGGER tunable_no_less BEFORE DELETE ON tunable
BEGIN
	SELECT RAISE(ABORT, 'what can be tuned is what the game knows: there is no taking any of it away');
END;

-- A plant. 1 is beside the door, to its west, 2 to its east, and 3 is on the island
CREATE TABLE plant (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'plain' CHECK (state IN ('plain', 'marked')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO plant (id, state, x, y) VALUES
	(1, 'plain', 8, 1),
	(2, 'plain', 13, 1),
	(3, 'plain', 12, 16);

-- The door of the house, in the wall to the north
CREATE TABLE door (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'shut' CHECK (state IN ('shut', 'open')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO door (id, state, x, y) VALUES
	(1, 'shut', 10, 1);

-- Whaley's toy. It floats, and where it lies in the water it can be stood on
CREATE TABLE toy (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'aboard' CHECK (state IN ('aboard', 'afloat')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top
	across INTEGER NOT NULL DEFAULT 8 CHECK (typeof(across) = 'integer' AND (across >= 0 AND across < 16)), -- and so many parts further to the right, from the left edge of that cell
	down INTEGER NOT NULL DEFAULT 8 CHECK (typeof(down) = 'integer' AND (down >= 0 AND down < 16)) -- and so many parts further down, from its top edge
);

INSERT INTO toy (id, state, x, y, across, down) VALUES
	(1, 'aboard', 9, 14, 8, 8);

-- Who comes after Whaley, unless both plants beside the door are marked
CREATE TABLE visitor (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'away' CHECK (state IN ('away', 'there')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO visitor (id, state, x, y) VALUES
	(1, 'away', 11, 18);

-- Whaley, whom somebody plays
CREATE TABLE player (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'island' CHECK (state IN ('island', 'north_of_island', 'west_of_island', 'east_of_island', 'west_bank', 'north_bank', 'east_bank', 'inside')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top
	across INTEGER NOT NULL DEFAULT 8 CHECK (typeof(across) = 'integer' AND (across >= 0 AND across < 16)), -- and so many parts further to the right, from the left edge of that cell
	down INTEGER NOT NULL DEFAULT 8 CHECK (typeof(down) = 'integer' AND (down >= 0 AND down < 16)), -- and so many parts further down, from its top edge
	height INTEGER NOT NULL DEFAULT 16 CHECK (typeof(height) = 'integer' AND (height >= 0 AND height < 64)), -- how high he stands, in parts: 0 in the water, 16 on the island or on the toy, 32 on a bank
	face INTEGER NOT NULL DEFAULT 0 CHECK (typeof(face) = 'integer' AND (face >= 0 AND face < 4)), -- which way he looks: 0 north, 1 east, 2 south, 3 west
	wet INTEGER NOT NULL DEFAULT 0 CHECK (typeof(wet) = 'integer' AND (wet >= 0 AND wet < 2)) -- 1 if he has been in the water with the toy on his back, and shakes himself when he is out of it
);

INSERT INTO player (id, state, x, y, across, down, height, face, wet) VALUES
	(1, 'island', 9, 14, 8, 8, 16, 0, 0);

-- Who sends something to the game, or changes its world: somebody at the keys, a program, a language model
CREATE TABLE actor (
	id INTEGER PRIMARY KEY,
	name TEXT NOT NULL UNIQUE,
	kind TEXT NOT NULL CHECK (kind IN ('person', 'llm', 'program'))
);

-- What somebody can be to a game. One can be several of these.
CREATE TABLE role (
	name TEXT PRIMARY KEY,
	says TEXT NOT NULL
) WITHOUT ROWID;

INSERT INTO role (name, says) VALUES
	('player', 'sends the game what its keys say'),
	('viewer', 'watches a game, or goes through its log'),
	('designer', 'changes the world, while the game runs or between games');

-- Who has been what: the game writes it down when somebody plays, and when somebody changes the world
CREATE TABLE member (
	actor INTEGER NOT NULL REFERENCES actor (id),
	role TEXT NOT NULL REFERENCES role (name),
	PRIMARY KEY (actor, role)
) WITHOUT ROWID;

-- What a line of the log can be: something that is sent to the game, something that the game tells itself, a row that
-- gets to another state, something that is changed from outside, or something that the game tunes because of its log
CREATE TABLE kind (
	name TEXT PRIMARY KEY,
	source TEXT NOT NULL CHECK (source IN ('input', 'game', 'state', 'change', 'difficulty')),
	says TEXT NOT NULL, -- what it is
	story TEXT NOT NULL -- a sentence for whoever reads along, with # for the number of the row, $ for what is there now and % for what was there before; empty if there is nothing to tell
) WITHOUT ROWID;

INSERT INTO kind (name, source, says, story) VALUES
	('start', 'input', 'The game begins.', ''),
	('look', 'input', 'Whaley looks around.', ''),
	('inventory', 'input', 'What does Whaley carry?', ''),
	('north', 'input', 'Whaley goes north.', ''),
	('east', 'input', 'Whaley goes east.', ''),
	('south', 'input', 'Whaley goes south.', ''),
	('west', 'input', 'Whaley goes west.', ''),
	('take', 'input', 'Whaley takes the toy.', ''),
	('stand', 'input', 'Whaley stands on the toy.', ''),
	('mark', 'input', 'Whaley marks this plant, or the one that is there if none is named.', ''),
	('call', 'input', 'Whaley calls.', ''),
	('wait', 'input', 'Time passes.', ''),
	('tells', 'game', 'The story tells the text with this number.', ''),
	('stops', 'game', 'The story stops in the middle of a turn: which exception that is, and in which line of it.', ''),
	('plant.plain', 'state', '', ''),
	('plant.marked', 'state', '', 'Plant # is marked.');

INSERT INTO kind (name, source, says, story) VALUES
	('door.shut', 'state', '', ''),
	('door.open', 'state', '', 'The door is open.'),
	('toy.aboard', 'state', '', 'The toy is on Whaley''s back.'),
	('toy.afloat', 'state', '', 'The toy is in the water.'),
	('visitor.away', 'state', '', ''),
	('visitor.there', 'state', '', 'A visitor is at the door.'),
	('player.island', 'state', '', 'Whaley is on the island.'),
	('player.north_of_island', 'state', '', 'Whaley is in the water north of the island.'),
	('player.west_of_island', 'state', '', 'Whaley is in the water west of the island.'),
	('player.east_of_island', 'state', '', 'Whaley is in the water east of the island.'),
	('player.west_bank', 'state', '', 'Whaley is on the west bank.'),
	('player.north_bank', 'state', '', 'Whaley is on the north bank.'),
	('player.east_bank', 'state', '', 'Whaley is on the east bank.'),
	('player.inside', 'state', '', 'Whaley is in the house.'),
	('plant:x', 'change', 'The x of a row of plant has been changed from outside.', 'The x of plant # is $ now, and was %.'),
	('plant:y', 'change', 'The y of a row of plant has been changed from outside.', 'The y of plant # is $ now, and was %.');

INSERT INTO kind (name, source, says, story) VALUES
	('plant+', 'change', 'A row of plant has been put into the world from outside.', 'There is a new plant, #.'),
	('plant-', 'change', 'A row of plant has been taken out of the world from outside.', 'Plant # is gone.'),
	('door:x', 'change', 'The x of a row of door has been changed from outside.', 'The x of door # is $ now, and was %.'),
	('door:y', 'change', 'The y of a row of door has been changed from outside.', 'The y of door # is $ now, and was %.'),
	('door+', 'change', 'A row of door has been put into the world from outside.', 'There is a new door, #.'),
	('door-', 'change', 'A row of door has been taken out of the world from outside.', 'Door # is gone.'),
	('toy:x', 'change', 'The x of a row of toy has been changed from outside.', 'The x of toy # is $ now, and was %.'),
	('toy:y', 'change', 'The y of a row of toy has been changed from outside.', 'The y of toy # is $ now, and was %.'),
	('toy:across', 'change', 'The across of a row of toy has been changed from outside.', 'The across of toy # is $ now, and was %.'),
	('toy:down', 'change', 'The down of a row of toy has been changed from outside.', 'The down of toy # is $ now, and was %.'),
	('toy+', 'change', 'A row of toy has been put into the world from outside.', 'There is a new toy, #.'),
	('toy-', 'change', 'A row of toy has been taken out of the world from outside.', 'Toy # is gone.'),
	('visitor:x', 'change', 'The x of a row of visitor has been changed from outside.', 'The x of visitor # is $ now, and was %.'),
	('visitor:y', 'change', 'The y of a row of visitor has been changed from outside.', 'The y of visitor # is $ now, and was %.'),
	('visitor+', 'change', 'A row of visitor has been put into the world from outside.', 'There is a new visitor, #.'),
	('visitor-', 'change', 'A row of visitor has been taken out of the world from outside.', 'Visitor # is gone.');

INSERT INTO kind (name, source, says, story) VALUES
	('player:x', 'change', 'The x of a row of player has been changed from outside.', 'The x of player # is $ now, and was %.'),
	('player:y', 'change', 'The y of a row of player has been changed from outside.', 'The y of player # is $ now, and was %.'),
	('player:across', 'change', 'The across of a row of player has been changed from outside.', 'The across of player # is $ now, and was %.'),
	('player:down', 'change', 'The down of a row of player has been changed from outside.', 'The down of player # is $ now, and was %.'),
	('player:height', 'change', 'The height of a row of player has been changed from outside.', 'The height of player # is $ now, and was %.'),
	('player:face', 'change', 'The face of a row of player has been changed from outside.', 'The face of player # is $ now, and was %.'),
	('player:wet', 'change', 'The wet of a row of player has been changed from outside.', 'The wet of player # is $ now, and was %.'),
	('player+', 'change', 'A row of player has been put into the world from outside.', 'There is a new player, #.'),
	('player-', 'change', 'A row of player has been taken out of the world from outside.', 'Player # is gone.');

-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row
-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What
-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.
CREATE TABLE event (
	seq INTEGER PRIMARY KEY, -- in this order
	tick INTEGER NOT NULL, -- in this tick
	actor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself
	kind TEXT NOT NULL CHECK (kind IN ('start', 'look', 'inventory', 'north', 'east', 'south', 'west', 'take', 'stand', 'mark', 'call', 'wait', 'tells', 'stops', 'plant.plain', 'plant.marked', 'door.shut', 'door.open', 'toy.aboard', 'toy.afloat', 'visitor.away', 'visitor.there', 'player.island', 'player.north_of_island', 'player.west_of_island', 'player.east_of_island', 'player.west_bank', 'player.north_bank', 'player.east_bank', 'player.inside', 'plant:x', 'plant:y', 'plant+', 'plant-', 'door:x', 'door:y', 'door+', 'door-', 'toy:x', 'toy:y', 'toy:across', 'toy:down', 'toy+', 'toy-', 'visitor:x', 'visitor:y', 'visitor+', 'visitor-', 'player:x', 'player:y', 'player:across', 'player:down', 'player:height', 'player:face', 'player:wet', 'player+', 'player-')),
	entity INTEGER NOT NULL DEFAULT 0, -- the row that it is for, or 0: every row that listens
	a INTEGER NOT NULL DEFAULT 0, -- what it carries: of a change, what is there now
	b INTEGER NOT NULL DEFAULT 0, -- and what was there before
	cause INTEGER REFERENCES event (seq) -- the line that it comes of, if that is in the log
);

-- The lines of a kind, in the order of their ticks: what is counted of the log is found by this, and what is
-- counted of its last ticks without reading the rest
CREATE INDEX event_by_kind ON event (kind, tick, entity);

-- What happens, a sentence each, and when: minutes and seconds
CREATE VIEW story AS
SELECT event.seq, event.tick, printf('%d:%02d', event.tick / 60, event.tick / 1 % 60) AS time,
	replace(replace(replace(kind.story, '#', event.entity), '$', event.a), '%', event.b) AS line
FROM event JOIN kind ON kind.name = event.kind
WHERE kind.story <> ''
ORDER BY event.seq;

-- What was changed from outside, when, and by whom. A game that has none of it was only played.
CREATE VIEW change AS
SELECT event.seq, event.tick, actor.name AS actor, event.kind, event.entity, event.a AS now, event.b AS was
FROM event JOIN kind ON kind.name = event.kind JOIN actor ON actor.id = event.actor
WHERE kind.source IN ('change', 'state')
ORDER BY event.seq;

-- Where the game was gone back to, to be played on from there in a file of its own, which is this one:
-- a row for each time, in the order in which it happened. A game that was never gone back to has none.
CREATE TABLE retry (
	id INTEGER PRIMARY KEY, -- the first time, the second, and so on
	tick INTEGER NOT NULL CHECK (tick >= 0), -- the tick that it was gone back to
	played INTEGER NOT NULL CHECK (played >= tick), -- how many ticks had been played by then
	actor INTEGER REFERENCES actor (id) -- who went back, if they said who they are
);

-- How many ticks the file has of the game: what is counted of the log is counted as far as that
CREATE VIEW now (tick) AS
SELECT CAST(value AS INTEGER) FROM meta WHERE key = 'tick';

-- What the log comes to: a number for each thing that the game counts of it
CREATE VIEW tally (id, name, value, says) AS
SELECT 1, 'turns', (SELECT tick FROM now), 'Turns that have been played'
UNION ALL SELECT 2, 'shakes', (SELECT count(*) FROM event WHERE kind = 'toy.afloat' AND tick <= (SELECT tick FROM now)), 'Times that the toy has come off Whaley''s back'
UNION ALL SELECT 3, 'marks', (SELECT count(*) FROM event WHERE kind = 'plant.marked' AND tick <= (SELECT tick FROM now)), 'Plants that are marked'
UNION ALL SELECT 4, 'calls', (SELECT count(*) FROM event WHERE kind = 'call' AND tick <= (SELECT tick FROM now)), 'Times that Whaley has called'
UNION ALL SELECT 5, 'visits', (SELECT count(*) FROM event WHERE kind = 'visitor.there' AND tick <= (SELECT tick FROM now)), 'Times that a visitor has come'
UNION ALL SELECT 6, 'back', (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)), 'Times that the game was gone back to, and played on from there';

-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or
-- takes from it. It looks at its log once in 0 ticks. `wants` is what the log says is to be added, which is no
-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has
-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.
CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS
SELECT 0, '', 0, 0, '', 0, 0, 0 WHERE 0;

-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to
CREATE VIEW tuned (name, value, adds, comes_to) AS
SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)
FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;

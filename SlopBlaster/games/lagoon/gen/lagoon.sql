-- Lagoon: A gray whale calf has to eat, to breathe, and to find its mother.
--
-- The world, and all that happens in it, as the tables of one SQLite file. SlopBlaster's schema wrote this from
-- games/lagoon/Lagoon.scala: to change it, change that, and run "make gen". It takes SQLite 3.25 or later.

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

INSERT INTO tunable (name, value, says) VALUES
	('sink_every', 12, 'ticks until a calf that does nothing is one cell deeper'),
	('breath', 600, 'ticks that a calf can stay away from the air'),
	('drift_every', 8, 'ticks from one cell of a jellyfish''s way to the next'),
	('hunger', 5, 'krill that a calf has to eat before its mother takes it along'),
	('snap_every', 100, 'ticks that a crab snaps for, and then rests for'),
	('fright', 200, 'ticks of air that a nip costs a calf'),
	('ease', 100, 'ticks of air more that a calf has for each time that the game was gone back to'),
	('calm', 50, 'ticks of air less that a nip costs for each nip of the last minute');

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

-- A cell at the surface, where a calf can breathe
CREATE TABLE air (
	id INTEGER PRIMARY KEY,
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO air (id, x, y) VALUES
	(1, 1, 0),
	(2, 2, 0),
	(3, 3, 0),
	(4, 4, 0),
	(5, 5, 0),
	(6, 6, 0),
	(7, 7, 0),
	(8, 8, 0),
	(9, 9, 0),
	(10, 10, 0),
	(11, 11, 0),
	(12, 12, 0),
	(13, 13, 0),
	(14, 14, 0),
	(15, 15, 0),
	(16, 16, 0),
	(17, 17, 0),
	(18, 18, 0),
	(19, 19, 0),
	(20, 20, 0),
	(21, 21, 0),
	(22, 22, 0);

-- A cell of rock, which nothing gets through
CREATE TABLE wall (
	id INTEGER PRIMARY KEY,
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO wall (id, x, y) VALUES
	(1, 0, 0),
	(2, 23, 0),
	(3, 0, 1),
	(4, 19, 1),
	(5, 20, 1),
	(6, 21, 1),
	(7, 22, 1),
	(8, 23, 1),
	(9, 0, 2),
	(10, 8, 2),
	(11, 9, 2),
	(12, 10, 2),
	(13, 11, 2),
	(14, 20, 2),
	(15, 21, 2),
	(16, 22, 2),
	(17, 23, 2),
	(18, 0, 3),
	(19, 1, 3),
	(20, 2, 3),
	(21, 3, 3),
	(22, 11, 3),
	(23, 15, 3),
	(24, 16, 3),
	(25, 17, 3),
	(26, 18, 3),
	(27, 19, 3),
	(28, 20, 3),
	(29, 21, 3),
	(30, 22, 3),
	(31, 23, 3),
	(32, 0, 4);

INSERT INTO wall (id, x, y) VALUES
	(33, 11, 4),
	(34, 23, 4),
	(35, 0, 5),
	(36, 11, 5),
	(37, 23, 5),
	(38, 0, 6),
	(39, 5, 6),
	(40, 6, 6),
	(41, 7, 6),
	(42, 8, 6),
	(43, 9, 6),
	(44, 10, 6),
	(45, 11, 6),
	(46, 23, 6),
	(47, 0, 7),
	(48, 18, 7),
	(49, 23, 7),
	(50, 0, 8),
	(51, 18, 8),
	(52, 23, 8),
	(53, 0, 9),
	(54, 7, 9),
	(55, 8, 9),
	(56, 9, 9),
	(57, 10, 9),
	(58, 18, 9),
	(59, 23, 9),
	(60, 0, 10),
	(61, 10, 10),
	(62, 23, 10),
	(63, 0, 11),
	(64, 1, 11);

INSERT INTO wall (id, x, y) VALUES
	(65, 2, 11),
	(66, 3, 11),
	(67, 4, 11),
	(68, 5, 11),
	(69, 6, 11),
	(70, 7, 11),
	(71, 8, 11),
	(72, 9, 11),
	(73, 10, 11),
	(74, 11, 11),
	(75, 12, 11),
	(76, 13, 11),
	(77, 14, 11),
	(78, 15, 11),
	(79, 16, 11),
	(80, 17, 11),
	(81, 18, 11),
	(82, 19, 11),
	(83, 20, 11),
	(84, 21, 11),
	(85, 22, 11),
	(86, 23, 11);

-- Something to eat
CREATE TABLE krill (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'adrift' CHECK (state IN ('adrift', 'eaten')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO krill (id, state, x, y) VALUES
	(1, 'adrift', 19, 2),
	(2, 'adrift', 3, 4),
	(3, 'adrift', 3, 8),
	(4, 'adrift', 20, 8),
	(5, 'adrift', 14, 10);

-- Where the calf has to get to, once it has eaten
CREATE TABLE mother (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'waiting' CHECK (state IN ('waiting', 'together')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer') -- cells from the top
);

INSERT INTO mother (id, state, x, y) VALUES
	(1, 'waiting', 3, 10);

-- A jellyfish, which goes up and down, and stings
CREATE TABLE jelly (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'rising' CHECK (state IN ('rising', 'sinking')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top
	next INTEGER NOT NULL DEFAULT 0 CHECK (typeof(next) = 'integer') -- the tick of its next move
);

INSERT INTO jelly (id, state, x, y, next) VALUES
	(1, 'rising', 7, 5, 0),
	(2, 'rising', 16, 5, 0),
	(3, 'sinking', 13, 8, 0);

-- A crab on its ledge, which snaps for a while, and then rests
CREATE TABLE crab (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'resting' CHECK (state IN ('resting', 'snapping', 'nipping', 'gone')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top
	next INTEGER NOT NULL DEFAULT 100 CHECK (typeof(next) = 'integer') -- the tick in which it begins to rest, or to snap again
);

INSERT INTO crab (id, state, x, y, next) VALUES
	(1, 'snapping', 18, 2, 100);

-- The gray whale calf that somebody plays
CREATE TABLE calf (
	id INTEGER PRIMARY KEY,
	state TEXT NOT NULL DEFAULT 'swimming' CHECK (state IN ('swimming', 'stung', 'drowned', 'home')),
	x INTEGER NOT NULL DEFAULT 0 CHECK (typeof(x) = 'integer'), -- cells from the left
	y INTEGER NOT NULL DEFAULT 0 CHECK (typeof(y) = 'integer'), -- cells from the top
	air INTEGER NOT NULL DEFAULT 0 CHECK (typeof(air) = 'integer'), -- the tick of its last breath
	sink INTEGER NOT NULL DEFAULT 12 CHECK (typeof(sink) = 'integer'), -- the tick in which it sinks by a cell, if nobody does anything
	eaten INTEGER NOT NULL DEFAULT 0 CHECK (typeof(eaten) = 'integer' AND eaten >= 0) -- so much krill it has eaten
);

INSERT INTO calf (id, state, x, y, air, sink, eaten) VALUES
	(1, 'swimming', 3, 1, 0, 12, 0);

-- What is seen of a row, where it hits, and where it can be hurt: boxes, in parts of a cell, of which a cell has 16,
-- from the upper left corner of the cell that the row is in. A box that is not wide or not high is none. The game takes
-- up a change of x, y, w or h while it runs, and writes it into the log.
CREATE TABLE box (
	id INTEGER PRIMARY KEY,
	component TEXT NOT NULL, -- whose it is
	state TEXT NOT NULL, -- in which of its states; empty for all of them
	kind TEXT NOT NULL CHECK (kind IN ('body', 'hit', 'hurt')), -- what is seen, where it hits, where it can be hurt
	side TEXT NOT NULL CHECK (side IN ('player', 'enemy', 'hazard', 'target')), -- on which side its rows are
	x INTEGER NOT NULL CHECK (typeof(x) = 'integer'),
	y INTEGER NOT NULL CHECK (typeof(y) = 'integer'),
	w INTEGER NOT NULL CHECK (typeof(w) = 'integer' AND w >= 0),
	h INTEGER NOT NULL CHECK (typeof(h) = 'integer' AND h >= 0),
	UNIQUE (component, state, kind)
);

INSERT INTO box (id, component, state, kind, side, x, y, w, h) VALUES
	(1, 'krill', '', 'body', 'target', 0, 0, 16, 16),
	(2, 'krill', 'adrift', 'hurt', 'target', 0, 0, 16, 16),
	(3, 'krill', 'eaten', 'hurt', 'target', 0, 0, 0, 0),
	(4, 'mother', '', 'body', 'target', 0, 0, 16, 16),
	(5, 'mother', 'waiting', 'hurt', 'target', 0, 0, 16, 16),
	(6, 'mother', 'together', 'hurt', 'target', 0, 0, 0, 0),
	(7, 'jelly', '', 'body', 'hazard', 0, 0, 16, 16),
	(8, 'jelly', 'rising', 'hit', 'hazard', 4, 4, 8, 8),
	(9, 'jelly', 'sinking', 'hit', 'hazard', 4, 4, 8, 8),
	(10, 'crab', '', 'body', 'enemy', 0, 0, 16, 16),
	(11, 'crab', 'resting', 'hit', 'enemy', 0, 0, 0, 0),
	(12, 'crab', 'snapping', 'hit', 'enemy', 4, 4, 8, 8),
	(13, 'crab', 'nipping', 'hit', 'enemy', 0, 0, 0, 0),
	(14, 'crab', 'gone', 'hit', 'enemy', 0, 0, 0, 0),
	(15, 'crab', 'resting', 'hurt', 'enemy', -4, 0, 24, 16),
	(16, 'crab', 'snapping', 'hurt', 'enemy', 0, 0, 0, 0),
	(17, 'crab', 'nipping', 'hurt', 'enemy', 0, 0, 0, 0),
	(18, 'crab', 'gone', 'hurt', 'enemy', 0, 0, 0, 0),
	(19, 'calf', '', 'body', 'player', 0, 0, 16, 16),
	(20, 'calf', 'swimming', 'hit', 'player', 0, 0, 16, 16),
	(21, 'calf', 'stung', 'hit', 'player', 0, 0, 0, 0),
	(22, 'calf', 'drowned', 'hit', 'player', 0, 0, 0, 0),
	(23, 'calf', 'home', 'hit', 'player', 0, 0, 0, 0),
	(24, 'calf', 'swimming', 'hurt', 'player', 6, 6, 4, 4),
	(25, 'calf', 'stung', 'hurt', 'player', 0, 0, 0, 0),
	(26, 'calf', 'drowned', 'hurt', 'player', 0, 0, 0, 0),
	(27, 'calf', 'home', 'hurt', 'player', 0, 0, 0, 0);

-- The boxes are those that the game knows: one can be moved, and made larger or smaller, and nothing else
CREATE TRIGGER box_stays BEFORE UPDATE OF id, component, state, kind, side ON box
BEGIN
	SELECT RAISE(ABORT, 'a box stays whose it is: its x, y, w and h are what can be changed');
END;

CREATE TRIGGER box_no_more BEFORE INSERT ON box
BEGIN
	SELECT RAISE(ABORT, 'the boxes are those that the game knows: there is no making another');
END;

CREATE TRIGGER box_no_less BEFORE DELETE ON box
BEGIN
	SELECT RAISE(ABORT, 'the boxes are those that the game knows: one that is to be none is made 0 wide');
END;

-- Boxes that are not generous to whoever plays. This has to be empty, and the file sees to it that it stays so. Where
-- the player can be hurt, and where what is against the player hits, lies inside what is seen, with 2 to spare on every
-- side, and is small: no more than one part in 4 of what is seen, across and down, where the player can be hurt, and
-- one part in 2 where the others hit. Where the player hits, and where the others can be hurt, covers what is seen.
CREATE VIEW ungenerous AS
SELECT box.id, box.component, box.state, box.kind
FROM box JOIN box AS body ON body.component = box.component AND body.kind = 'body'
WHERE box.kind <> 'body' AND box.w > 0 AND box.h > 0 AND CASE
	WHEN box.side = 'player' AND box.kind = 'hurt' THEN
		box.x < body.x + 2 OR box.y < body.y + 2 OR box.x + box.w > body.x + body.w - 2 OR box.y + box.h > body.y + body.h - 2
		OR box.w * 4 > body.w OR box.h * 4 > body.h
	WHEN box.side <> 'player' AND box.kind = 'hit' THEN
		box.x < body.x + 2 OR box.y < body.y + 2 OR box.x + box.w > body.x + body.w - 2 OR box.y + box.h > body.y + body.h - 2
		OR box.w * 2 > body.w OR box.h * 2 > body.h
	ELSE
		box.x > body.x OR box.y > body.y OR box.x + box.w < body.x + body.w OR box.y + box.h < body.y + body.h
	END;

CREATE TRIGGER box_generous AFTER UPDATE OF x, y, w, h ON box
WHEN EXISTS (SELECT 1 FROM ungenerous WHERE component = NEW.component)
BEGIN
	SELECT RAISE(ABORT, 'a box has to stay generous: inside what is seen, with 2 to spare, and no more than one part in 4 of it each way where the player can be hurt, or one in 2 where others hit; and around what is seen where the player hits and where others can be hurt');
END;

-- Who hits whom: the rules of the game about a hit, in their order, each with the kind of row that hits and the kind
-- that is hurt.
CREATE VIEW hit_rule (id, name, hitter, hurt, says) AS
VALUES
	(1, 'sting', 'jelly', 'calf', 'A jellyfish gets to a calf.'),
	(2, 'eat', 'calf', 'krill', 'A calf gets to krill.'),
	(3, 'welcome', 'calf', 'mother', 'A calf that has eaten enough gets to its mother.'),
	(4, 'nip', 'crab', 'calf', 'A crab gets to a calf.'),
	(5, 'chase', 'calf', 'crab', 'A calf gets to a crab.');

-- How near two rows have to be for a hit to count: for every rule about a hit, every state of the row that hits and
-- every state of the row that is hurt in which both have a box. It counts when the row that is hurt is less than
-- from_left parts to the left of the row that hits, less than from_above above it, and so on, each counted from where
-- the one row is to where the other is. seen_left and the others say the same of what is seen of the two, which is
-- where they are seen to meet.
CREATE VIEW near AS
SELECT hit_rule.id AS id, hit.id AS hit_box, hurt.id AS hurt_box, hit_rule.name AS rule,
	hit.component AS hitter, hit.state AS hitter_state, hurt.component AS hurt, hurt.state AS hurt_state,
	hit.w AS hit_w, hit.h AS hit_h, mine.w AS hitter_w, mine.h AS hitter_h,
	hurt.w AS hurt_w, hurt.h AS hurt_h, theirs.w AS seen_w, theirs.h AS seen_h,
	hurt.x + hurt.w - hit.x AS from_left, hurt.y + hurt.h - hit.y AS from_above,
	hit.x + hit.w - hurt.x AS from_right, hit.y + hit.h - hurt.y AS from_below,
	theirs.x + theirs.w - mine.x AS seen_left, theirs.y + theirs.h - mine.y AS seen_above,
	mine.x + mine.w - theirs.x AS seen_right, mine.y + mine.h - theirs.y AS seen_below
FROM hit_rule
JOIN box AS hit ON hit.component = hit_rule.hitter AND hit.kind = 'hit' AND hit.w > 0 AND hit.h > 0
JOIN box AS hurt ON hurt.component = hit_rule.hurt AND hurt.kind = 'hurt' AND hurt.w > 0 AND hurt.h > 0
JOIN box AS mine ON mine.component = hit_rule.hitter AND mine.kind = 'body'
JOIN box AS theirs ON theirs.component = hit_rule.hurt AND theirs.kind = 'body';

-- What the boxes come to when the game runs. A row is in a cell, and a cell has 16 parts, so a hit counts as far as
-- cells_left cells to the left of the row that hits, cells_above above it, and so on, which is cells of them in all.
-- says is all of it as a sentence. It follows the boxes as they are, so it says what a change of one comes to.
CREATE VIEW meeting AS
SELECT id, hit_box, hurt_box, rule, hitter, hitter_state, hurt, hurt_state,
	from_left, from_above, from_right, from_below, seen_left, seen_above, seen_right, seen_below,
	cells_left, cells_above, cells_right, cells_below,
	max(0, cells_left + cells_right + 1) * max(0, cells_above + cells_below + 1) AS cells,
	rule || ', ' || hitter || CASE WHEN hitter_state = '' THEN '' ELSE ' ' || hitter_state END
		|| ' and ' || hurt || CASE WHEN hurt_state = '' THEN '' ELSE ' ' || hurt_state END
		|| ': the ' || hitter || ' hits in ' || hit_w || ' x ' || hit_h || ' of the ' || hitter_w || ' x ' || hitter_h
		|| ' that is seen of it, and the ' || hurt || ' can be hurt in ' || hurt_w || ' x ' || hurt_h || ' of ' || seen_w || ' x ' || seen_h
		|| '. It counts when the ' || hurt || ' is nearer than ' || from_left || ' parts to the left of the ' || hitter || ', '
		|| from_above || ' above, ' || from_right || ' to the right and ' || from_below || ' below, where what is seen of them meets at '
		|| seen_left || ', ' || seen_above || ', ' || seen_right || ' and ' || seen_below || '. '
		|| CASE
			WHEN cells_left + cells_right < 0 OR cells_above + cells_below < 0 THEN 'On the grid it never counts.'
			WHEN cells_left = 0 AND cells_above = 0 AND cells_right = 0 AND cells_below = 0 THEN 'On the grid that is the same cell and no other.'
			ELSE 'On the grid that is ' || ((cells_left + cells_right + 1) * (cells_above + cells_below + 1)) || ' cells: as far as '
				|| cells_left || ' to the left, ' || cells_above || ' above, ' || cells_right || ' to the right and ' || cells_below || ' below.'
			END AS says
FROM (
	SELECT *,
		CASE WHEN from_left > 0 THEN (from_left - 1) / 16 ELSE -((16 - from_left) / 16) END AS cells_left,
		CASE WHEN from_above > 0 THEN (from_above - 1) / 16 ELSE -((16 - from_above) / 16) END AS cells_above,
		CASE WHEN from_right > 0 THEN (from_right - 1) / 16 ELSE -((16 - from_right) / 16) END AS cells_right,
		CASE WHEN from_below > 0 THEN (from_below - 1) / 16 ELSE -((16 - from_below) / 16) END AS cells_below
	FROM near
)
ORDER BY id, hit_box, hurt_box;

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
	('left', 'input', 'Swim a cell to the left.', ''),
	('right', 'input', 'Swim a cell to the right.', ''),
	('up', 'input', 'Swim a cell up.', ''),
	('down', 'input', 'Swim a cell down.', ''),
	('sting', 'game', 'A jellyfish has got to a calf.', ''),
	('bite', 'game', 'A calf has got to this krill.', ''),
	('ate', 'game', 'A calf has eaten.', ''),
	('welcome', 'game', 'A calf that has eaten enough is where its mother is.', ''),
	('reunite', 'game', 'Her calf is back.', ''),
	('nip', 'game', 'A crab has got to this calf.', ''),
	('nipped', 'game', 'This crab has got to a calf.', ''),
	('chase', 'game', 'A calf has got to this crab.', ''),
	('krill.adrift', 'state', '', ''),
	('krill.eaten', 'state', '', 'Krill # is eaten.'),
	('mother.waiting', 'state', '', ''),
	('mother.together', 'state', '', 'The mother has her calf back.');

INSERT INTO kind (name, source, says, story) VALUES
	('jelly.rising', 'state', '', ''),
	('jelly.sinking', 'state', '', ''),
	('crab.resting', 'state', '', ''),
	('crab.snapping', 'state', '', ''),
	('crab.nipping', 'state', '', 'A crab nips the calf.'),
	('crab.gone', 'state', '', 'A crab scuttles off.'),
	('calf.swimming', 'state', '', ''),
	('calf.stung', 'state', '', 'A jellyfish stings the calf.'),
	('calf.drowned', 'state', '', 'The calf has no air left.'),
	('calf.home', 'state', '', 'The calf is with its mother.'),
	('air:x', 'change', 'The x of a row of air has been changed from outside.', 'The x of air # is $ now, and was %.'),
	('air:y', 'change', 'The y of a row of air has been changed from outside.', 'The y of air # is $ now, and was %.'),
	('air+', 'change', 'A row of air has been put into the world from outside.', 'There is a new air, #.'),
	('air-', 'change', 'A row of air has been taken out of the world from outside.', 'Air # is gone.'),
	('wall:x', 'change', 'The x of a row of wall has been changed from outside.', 'The x of wall # is $ now, and was %.'),
	('wall:y', 'change', 'The y of a row of wall has been changed from outside.', 'The y of wall # is $ now, and was %.');

INSERT INTO kind (name, source, says, story) VALUES
	('wall+', 'change', 'A row of wall has been put into the world from outside.', 'There is a new wall, #.'),
	('wall-', 'change', 'A row of wall has been taken out of the world from outside.', 'Wall # is gone.'),
	('krill:x', 'change', 'The x of a row of krill has been changed from outside.', 'The x of krill # is $ now, and was %.'),
	('krill:y', 'change', 'The y of a row of krill has been changed from outside.', 'The y of krill # is $ now, and was %.'),
	('krill+', 'change', 'A row of krill has been put into the world from outside.', 'There is a new krill, #.'),
	('krill-', 'change', 'A row of krill has been taken out of the world from outside.', 'Krill # is gone.'),
	('mother:x', 'change', 'The x of a row of mother has been changed from outside.', 'The x of mother # is $ now, and was %.'),
	('mother:y', 'change', 'The y of a row of mother has been changed from outside.', 'The y of mother # is $ now, and was %.'),
	('mother+', 'change', 'A row of mother has been put into the world from outside.', 'There is a new mother, #.'),
	('mother-', 'change', 'A row of mother has been taken out of the world from outside.', 'Mother # is gone.'),
	('jelly:x', 'change', 'The x of a row of jelly has been changed from outside.', 'The x of jelly # is $ now, and was %.'),
	('jelly:y', 'change', 'The y of a row of jelly has been changed from outside.', 'The y of jelly # is $ now, and was %.'),
	('jelly:next', 'change', 'The next of a row of jelly has been changed from outside.', 'The next of jelly # is $ now, and was %.'),
	('jelly+', 'change', 'A row of jelly has been put into the world from outside.', 'There is a new jelly, #.'),
	('jelly-', 'change', 'A row of jelly has been taken out of the world from outside.', 'Jelly # is gone.'),
	('crab:x', 'change', 'The x of a row of crab has been changed from outside.', 'The x of crab # is $ now, and was %.');

INSERT INTO kind (name, source, says, story) VALUES
	('crab:y', 'change', 'The y of a row of crab has been changed from outside.', 'The y of crab # is $ now, and was %.'),
	('crab:next', 'change', 'The next of a row of crab has been changed from outside.', 'The next of crab # is $ now, and was %.'),
	('crab+', 'change', 'A row of crab has been put into the world from outside.', 'There is a new crab, #.'),
	('crab-', 'change', 'A row of crab has been taken out of the world from outside.', 'Crab # is gone.'),
	('calf:x', 'change', 'The x of a row of calf has been changed from outside.', 'The x of calf # is $ now, and was %.'),
	('calf:y', 'change', 'The y of a row of calf has been changed from outside.', 'The y of calf # is $ now, and was %.'),
	('calf:air', 'change', 'The air of a row of calf has been changed from outside.', 'The air of calf # is $ now, and was %.'),
	('calf:sink', 'change', 'The sink of a row of calf has been changed from outside.', 'The sink of calf # is $ now, and was %.'),
	('calf:eaten', 'change', 'The eaten of a row of calf has been changed from outside.', 'The eaten of calf # is $ now, and was %.'),
	('calf+', 'change', 'A row of calf has been put into the world from outside.', 'There is a new calf, #.'),
	('calf-', 'change', 'A row of calf has been taken out of the world from outside.', 'Calf # is gone.'),
	('tune:sink_every', 'change', 'sink_every has been tuned from outside.', 'sink_every is $ now, and was %.'),
	('tune:breath', 'change', 'breath has been tuned from outside.', 'breath is $ now, and was %.'),
	('tune:drift_every', 'change', 'drift_every has been tuned from outside.', 'drift_every is $ now, and was %.'),
	('tune:hunger', 'change', 'hunger has been tuned from outside.', 'hunger is $ now, and was %.'),
	('tune:snap_every', 'change', 'snap_every has been tuned from outside.', 'snap_every is $ now, and was %.');

INSERT INTO kind (name, source, says, story) VALUES
	('tune:fright', 'change', 'fright has been tuned from outside.', 'fright is $ now, and was %.'),
	('tune:ease', 'change', 'ease has been tuned from outside.', 'ease is $ now, and was %.'),
	('tune:calm', 'change', 'calm has been tuned from outside.', 'calm is $ now, and was %.'),
	('box:x', 'change', 'The x of a box has been changed from outside.', 'The x of box # is $ now, and was %.'),
	('box:y', 'change', 'The y of a box has been changed from outside.', 'The y of box # is $ now, and was %.'),
	('box:w', 'change', 'The w of a box has been changed from outside.', 'The w of box # is $ now, and was %.'),
	('box:h', 'change', 'The h of a box has been changed from outside.', 'The h of box # is $ now, and was %.'),
	('adjust:breath', 'difficulty', 'The game adds something else to breath than it did, because of its log.', 'A calf has more air for each time that the game was gone back to: the game adds $ to breath now, and added % before.'),
	('adjust:fright', 'difficulty', 'The game adds something else to fright than it did, because of its log.', 'A nip costs a calf less for each nip of the last minute: the game adds $ to fright now, and added % before.');

-- The log: all that is sent to the game, all that is changed from outside, all that the game tells itself, every row
-- that gets to another state, and all that the game tunes because of its log, in the order in which it happens. What
-- comes from outside has an actor, and is all that it takes to play the game again: the rest follows from it.
CREATE TABLE event (
	seq INTEGER PRIMARY KEY, -- in this order
	tick INTEGER NOT NULL, -- in this tick
	actor INTEGER REFERENCES actor (id), -- who sent it or changed it, or nobody: the game itself
	kind TEXT NOT NULL CHECK (kind IN ('left', 'right', 'up', 'down', 'sting', 'bite', 'ate', 'welcome', 'reunite', 'nip', 'nipped', 'chase', 'krill.adrift', 'krill.eaten', 'mother.waiting', 'mother.together', 'jelly.rising', 'jelly.sinking', 'crab.resting', 'crab.snapping', 'crab.nipping', 'crab.gone', 'calf.swimming', 'calf.stung', 'calf.drowned', 'calf.home', 'air:x', 'air:y', 'air+', 'air-', 'wall:x', 'wall:y', 'wall+', 'wall-', 'krill:x', 'krill:y', 'krill+', 'krill-', 'mother:x', 'mother:y', 'mother+', 'mother-', 'jelly:x', 'jelly:y', 'jelly:next', 'jelly+', 'jelly-', 'crab:x', 'crab:y', 'crab:next', 'crab+', 'crab-', 'calf:x', 'calf:y', 'calf:air', 'calf:sink', 'calf:eaten', 'calf+', 'calf-', 'tune:sink_every', 'tune:breath', 'tune:drift_every', 'tune:hunger', 'tune:snap_every', 'tune:fright', 'tune:ease', 'tune:calm', 'box:x', 'box:y', 'box:w', 'box:h', 'adjust:breath', 'adjust:fright')),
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
SELECT event.seq, event.tick, printf('%d:%02d', event.tick / 1200, event.tick / 20 % 60) AS time,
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
SELECT 1, 'ticks', (SELECT tick FROM now), 'Ticks that the game has been played for'
UNION ALL SELECT 2, 'strokes', (SELECT count(*) FROM event WHERE kind IN ('left', 'right', 'up', 'down') AND tick <= (SELECT tick FROM now)), 'Strokes that the calf has swum'
UNION ALL SELECT 3, 'krill', (SELECT count(*) FROM event WHERE kind = 'krill.eaten' AND tick <= (SELECT tick FROM now)), 'Krill that the calf has eaten'
UNION ALL SELECT 4, 'nips', (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now)), 'Times that a crab has nipped the calf'
UNION ALL SELECT 5, 'crabs', (SELECT count(*) FROM event WHERE kind = 'crab.gone' AND tick <= (SELECT tick FROM now)), 'Crabs that the calf has chased off'
UNION ALL SELECT 6, 'stings', (SELECT count(*) FROM event WHERE kind = 'calf.stung' AND tick <= (SELECT tick FROM now)), 'Times that a jellyfish has stung the calf'
UNION ALL SELECT 7, 'back', (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)), 'Times that the game was gone back to, and played on from there';

-- How hard the game is, as far as that follows from its log: what the game adds to something that can be tuned, or
-- takes from it. It looks at its log once in 20 ticks. `wants` is what the log says is to be added, which is no
-- less than `least` and no more than `most`. `adds` is what the game adds: where the two are not the same, it has
-- not looked yet. And `comes_to` is what the game then goes by: what it is tuned to, and that added.
CREATE VIEW difficulty (id, tunable, least, most, says, wants, adds, comes_to) AS
SELECT 1, 'breath', 0, 300, 'A calf has more air for each time that the game was gone back to.',
	max(0, min(300, (SELECT value FROM tunable WHERE name = 'ease') * (SELECT coalesce(max(id), 0) FROM retry WHERE tick <= (SELECT tick FROM now)))),
	coalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0),
	(SELECT value FROM tunable WHERE name = 'breath') + coalesce((SELECT a FROM event WHERE kind = 'adjust:breath' ORDER BY seq DESC LIMIT 1), 0)
UNION ALL SELECT 2, 'fright', -150, 0, 'A nip costs a calf less for each nip of the last minute.',
	max(-150, min(0, 0 - (SELECT value FROM tunable WHERE name = 'calm') * (SELECT count(*) FROM event WHERE kind = 'nip' AND tick <= (SELECT tick FROM now) AND tick > (SELECT tick FROM now) - 1200))),
	coalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0),
	(SELECT value FROM tunable WHERE name = 'fright') + coalesce((SELECT a FROM event WHERE kind = 'adjust:fright' ORDER BY seq DESC LIMIT 1), 0);

-- What the game goes by: what each of these is tuned to, what the game adds to it, and what that comes to
CREATE VIEW tuned (name, value, adds, comes_to) AS
SELECT tunable.name, tunable.value, coalesce(difficulty.adds, 0), tunable.value + coalesce(difficulty.adds, 0)
FROM tunable LEFT JOIN difficulty ON difficulty.tunable = tunable.name;

-- A calf is never in rock. So this has to be empty.
CREATE VIEW broken_calf_in_rock AS
SELECT mine.id AS calf, its.id AS wall
FROM calf AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;

-- Nor is a jellyfish. So this has to be empty.
CREATE VIEW broken_jelly_in_rock AS
SELECT mine.id AS jelly, its.id AS wall
FROM jelly AS mine JOIN wall AS its ON mine.x = its.x AND mine.y = its.y;

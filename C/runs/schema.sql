-- Gray Whale's world, and what has been played in it: one SQLite file.
--
-- Lengths are the game's points, 32 to a tile. In a map they count from its lower left corner, and on the screen, where the
-- fingers are, from its upper left. Time counts in refreshes of a display that has 60 of them in a second, from the start of a
-- run on; refresh 0 is what there is to see before the first.
--
-- What has to be stored of a game is in run and input: it does the same again when it gets the same, and frame.digest tells
-- whether it did. All the rest follows from that, and is here so that one can ask for it.

PRAGMA application_id = 1466458476; -- "Whal"
PRAGMA user_version = 1;

---------------------------------------------------------------------------------------------------- the world

-- Each of the six levels, for the screen of the 3.5-inch iPhone (480 points high) and for the 4-inch one (568)
CREATE TABLE map (
	id     INTEGER PRIMARY KEY,
	level  INTEGER NOT NULL CHECK (level BETWEEN 1 AND 6),
	screen INTEGER NOT NULL CHECK (screen IN (480, 568)),
	title  TEXT    NOT NULL,
	width  INTEGER NOT NULL,                      -- in tiles
	height INTEGER NOT NULL,
	water  INTEGER NOT NULL CHECK (water IN (0, 1)),
	UNIQUE (level, screen)
) STRICT;

-- What a whale can't go through, or not from above. Where there is no tile there is air.
CREATE TABLE tile (
	map  INTEGER NOT NULL REFERENCES map (id),
	x    INTEGER NOT NULL,
	y    INTEGER NOT NULL,
	kind TEXT    NOT NULL CHECK (kind IN ('wall', 'ground')),    -- a whale stands on the lower edge of ground
	PRIMARY KEY (map, x, y)
) STRICT, WITHOUT ROWID;

-- What else is in a map when a level starts, by its middle. Flames burn always, or they take turns, two seconds each.
CREATE TABLE thing (
	map   INTEGER NOT NULL REFERENCES map (id),
	kind  TEXT    NOT NULL CHECK (kind IN ('whale', 'bubble', 'coin', 'flame', 'goal')),
	id    INTEGER NOT NULL,
	x     REAL    NOT NULL,
	y     REAL    NOT NULL,
	burns TEXT CHECK (burns IN ('always', 'even', 'odd')),
	PRIMARY KEY (map, kind, id),
	CHECK ((kind = 'flame') = (burns IS NOT NULL))
) STRICT, WITHOUT ROWID;

---------------------------------------------------------------------------------------------------- what is played

-- From starting the game to leaving it
CREATE TABLE run (
	id        INTEGER PRIMARY KEY,
	player    TEXT    NOT NULL,                   -- whose finger it is: 'person', 'Idris', 'monkey 7' ...
	guard     TEXT,                               -- who decides what of that gets to the game, if anybody does: 'Idris'
	game      TEXT    NOT NULL CHECK (game IN ('C', 'original')),
	date      TEXT,                               -- 2026-12-24 20:15:00, in UTC, if anybody knows it
	screen    INTEGER NOT NULL CHECK (screen IN (480, 568)),
	start_level INTEGER NOT NULL CHECK (start_level BETWEEN 0 AND 6),    -- 0 is the menu
	start_mode  INTEGER NOT NULL CHECK (start_mode BETWEEN 0 AND 2),     -- 0: two jumps off a bubble, 1: three, 2: as 0
	titles    INTEGER NOT NULL CHECK (titles IN (2010, 2026)),   -- the names of the levels are those of that year
	save      TEXT,                               -- the saved game that it went on from
	refreshes INTEGER NOT NULL DEFAULT 0          -- how long it was
) STRICT;

-- All that the game was given: a finger, what iOS would tell an app, and another size in its world, such as bubble.size
CREATE TABLE input (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	n       INTEGER NOT NULL,                     -- in this order
	refresh INTEGER NOT NULL,                     -- after this one, and before the next
	kind    TEXT    NOT NULL CHECK (kind IN ('began', 'moved', 'ended', 'cancelled',
	                                         'resign', 'activate', 'background', 'foreground', 'timechange',
	                                         'invincible', 'mortal') OR kind LIKE '%.%'),
	x       REAL,                                 -- on the screen. Of a size it is what that is from then on.
	y       REAL,
	who     TEXT,                                 -- if it wasn't the player: the guard
	PRIMARY KEY (run, n),
	CHECK ((kind IN ('began', 'moved')) = (x IS NOT NULL AND y IS NOT NULL))
) STRICT, WITHOUT ROWID;

-- What the player's finger did, where there was a guard to decide what of it became input
CREATE TABLE wish (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	n       INTEGER NOT NULL,
	refresh INTEGER NOT NULL,
	kind    TEXT    NOT NULL CHECK (kind IN ('began', 'moved', 'ended', 'cancelled')),
	x       REAL,
	y       REAL,
	PRIMARY KEY (run, n)
) STRICT, WITHOUT ROWID;

---------------------------------------------------------------------------------------------------- what follows

-- A level on the screen, from its start or the last coin on. A whale that dies gets another one.
CREATE TABLE life (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	id      INTEGER NOT NULL,                     -- from 1 on
	map     INTEGER NOT NULL REFERENCES map (id),
	mode    INTEGER NOT NULL,                     -- as run.start_mode
	started INTEGER NOT NULL,                     -- the first refresh with it, and the last
	ended   INTEGER NOT NULL,
	how     TEXT CHECK (how IN ('died', 'levelCompleted')),      -- if neither, the player left, or the recording stopped
	PRIMARY KEY (run, id)
) STRICT, WITHOUT ROWID;

-- The coins that a life begins without: after a death the game goes on with those that were left.
CREATE TABLE missing (
	run  INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	life INTEGER NOT NULL,
	coin INTEGER NOT NULL,
	PRIMARY KEY (run, life, coin)
) STRICT, WITHOUT ROWID;

-- When the flames that take turns begin to burn, and when they stop. They come up for a quarter of a second first, so for a
-- moment all of them are out.
CREATE TABLE turn (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	life    INTEGER NOT NULL,
	burns   TEXT    NOT NULL CHECK (burns IN ('even', 'odd')),   -- as in thing
	refresh INTEGER NOT NULL,
	lit     INTEGER NOT NULL CHECK (lit IN (0, 1)),
	PRIMARY KEY (run, life, burns, refresh)
) STRICT, WITHOUT ROWID;

-- What the game drew. While it is paused that is only every 15th refresh.
CREATE TABLE frame (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	refresh INTEGER NOT NULL,
	life    INTEGER,                              -- none on the menu
	tick    INTEGER,                              -- the level's own clock, which stands still in a pause
	x       REAL,                                 -- the whale's middle
	y       REAL,
	air     INTEGER CHECK (air BETWEEN 0 AND 3),  -- 0 on something, 1 on its way up, 2 on its way down, 3 falling
	digest  INTEGER,                              -- of everything that the game keeps, a few thousand items
	PRIMARY KEY (run, refresh)
) STRICT, WITHOUT ROWID;

-- A bubble, whenever something about it has changed. When it is gone there is an event: bubbleBurst.
CREATE TABLE bubble (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	life    INTEGER NOT NULL,
	id      INTEGER NOT NULL,
	refresh INTEGER NOT NULL,
	x       REAL    NOT NULL,
	y       REAL    NOT NULL,
	radius  REAL    NOT NULL,
	held    INTEGER NOT NULL CHECK (held IN (0, 1)),
	bounces INTEGER NOT NULL,                     -- so often the whale can still jump off it
	PRIMARY KEY (run, life, id, refresh)
) STRICT, WITHOUT ROWID;

-- What happens, one thing after the other: presentation/whaley_story.h
CREATE TABLE event (
	run     INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
	n       INTEGER NOT NULL,
	refresh INTEGER NOT NULL,                     -- the first that shows it
	life    INTEGER,
	tick    INTEGER NOT NULL,
	kind    TEXT    NOT NULL CHECK (kind IN ('menuShown', 'levelStarted', 'bubbleCreated', 'bubbleExpanded', 'bubbleReleased',
	                                         'bubbleBounce', 'bubbleCollision', 'bubbleBurst', 'landed', 'fell',
	                                         'coinCollected', 'died', 'levelCompleted', 'paused', 'resumed')),
	thing   INTEGER,                              -- which bubble, coin or flame
	side    INTEGER NOT NULL CHECK (side IN (-1, 0, 1)),         -- to the left or right
	amount  INTEGER NOT NULL,                     -- coins that are left, for instance
	x       REAL,
	y       REAL,
	who     TEXT,                                 -- whose finger it was, if it wasn't the player's
	PRIMARY KEY (run, n)
) STRICT, WITHOUT ROWID;

CREATE INDEX event_by_kind ON event (kind, thing);

---------------------------------------------------------------------------------------------------- the world at any moment

-- The flames that burn after a refresh
CREATE VIEW fire AS
SELECT frame.run, frame.refresh, frame.life, thing.id AS flame, thing.x, thing.y
FROM frame JOIN life ON life.run = frame.run AND life.id = frame.life
	CROSS JOIN (SELECT 'always' AS burns UNION ALL SELECT 'even' UNION ALL SELECT 'odd') AS those
	CROSS JOIN thing ON thing.map = life.map AND thing.kind = 'flame' AND thing.burns = those.burns
WHERE those.burns = 'always' OR
	(SELECT lit FROM turn WHERE turn.run = frame.run AND turn.life = frame.life AND turn.burns = those.burns
	 AND turn.refresh <= frame.refresh ORDER BY turn.refresh DESC LIMIT 1);

-- Everything that is there after a refresh, wherever it is by then
CREATE VIEW scene AS
WITH now AS NOT MATERIALIZED (
	SELECT frame.*, life.map FROM frame JOIN life ON life.run = frame.run AND life.id = frame.life
)
SELECT run, refresh, 'whale' AS kind, 0 AS id, x, y, NULL AS radius,
	CASE air WHEN 0 THEN 'rests' WHEN 1 THEN 'rises' WHEN 2 THEN 'sinks' ELSE 'falls' END AS state
FROM now
UNION ALL
SELECT run, refresh, kind, id, thing.x, thing.y, NULL, NULL
FROM now JOIN thing ON thing.map = now.map AND kind = 'goal'
UNION ALL
SELECT run, refresh, kind, id, thing.x, thing.y, NULL, NULL
FROM now JOIN thing ON thing.map = now.map AND kind = 'coin'
WHERE NOT EXISTS (SELECT 1 FROM event WHERE event.kind = 'coinCollected' AND event.thing = thing.id
                  AND event.run = now.run AND event.life = now.life AND event.refresh <= now.refresh)
	AND NOT EXISTS (SELECT 1 FROM missing WHERE missing.run = now.run AND missing.life = now.life AND coin = thing.id)
UNION ALL
SELECT run, refresh, 'flame', flame, x, y, NULL, 'burns'
FROM fire
UNION ALL
SELECT now.run, now.refresh, 'bubble', bubble.id, bubble.x, bubble.y, radius, iif(held, 'held', NULL)
FROM now JOIN bubble ON bubble.run = now.run AND bubble.life = now.life AND bubble.refresh =
	(SELECT max(refresh) FROM bubble AS b
	 WHERE b.run = now.run AND b.life = now.life AND b.id = bubble.id AND b.refresh <= now.refresh)
WHERE NOT EXISTS (SELECT 1 FROM event WHERE event.kind = 'bubbleBurst' AND event.thing = bubble.id
                  AND event.run = now.run AND event.life = now.life AND event.refresh <= now.refresh);

---------------------------------------------------------------------------------------------------- as text

-- What happens, in the sentences of --words
CREATE VIEW story AS
SELECT e.run, e.n, e.refresh, printf('%d:%02d ', tick / 3600, tick / 60 % 60) ||
	CASE WHEN who IS NULL THEN sentence ELSE who || ': ' || lower(substr(sentence, 1, 1)) || substr(sentence, 2) END AS line
FROM (
	SELECT event.*, CASE event.kind
		WHEN 'menuShown'       THEN 'The menu.'
		WHEN 'levelStarted'    THEN printf('Level %d, %s: %d coins.', map.level, map.title, amount)
		WHEN 'bubbleCreated'   THEN CASE
			WHEN amount > 30 AND side = 0 THEN 'A bubble far below it.'
			WHEN amount > 30   THEN 'A bubble far below its ' || iif(side < 0, 'left', 'right') || ' end.'
			WHEN side = 0      THEN 'A bubble right under it.'
			ELSE 'A bubble under its ' || iif(side < 0, 'left', 'right') || ' end.' END
		WHEN 'bubbleExpanded'  THEN 'A bubble is held, and swells.'
		WHEN 'bubbleReleased'  THEN 'The bubble is let go.'
		WHEN 'bubbleBounce'    THEN CASE side
			WHEN 0 THEN 'The whale jumps straight up.'
			ELSE 'The whale jumps to the ' || iif(side < 0, 'left', 'right') || '.' END
		WHEN 'bubbleCollision' THEN 'A bubble pushes the whale to the ' || iif(side < 0, 'left', 'right') || '.'
		WHEN 'bubbleBurst'     THEN 'A bubble bursts.'
		WHEN 'landed'          THEN 'The whale lands.'
		WHEN 'fell'            THEN 'The whale falls.'
		WHEN 'coinCollected'   THEN CASE amount
			WHEN 0 THEN 'The last coin.'
			WHEN 1 THEN 'A coin. One is left.'
			ELSE printf('A coin. %d are left.', amount) END
		WHEN 'died'            THEN 'A flame burns the whale.'
		WHEN 'levelCompleted'  THEN 'The whale is at the goal.'
		WHEN 'paused'          THEN 'The game is paused.'
		WHEN 'resumed'         THEN 'The game goes on.'
	END AS sentence
	FROM event LEFT JOIN life ON life.run = event.run AND life.id = event.life LEFT JOIN map ON map.id = life.map
) AS e
ORDER BY e.run, e.n;

-- A map in the letters of gray-whale-c-text, a character for a tile, from the top down
CREATE VIEW picture AS
WITH RECURSIVE number (i) AS (SELECT 0 UNION ALL SELECT i + 1 FROM number WHERE i < (SELECT max(max(width, height)) FROM map) - 1)
SELECT DISTINCT map, y, group_concat(letter, '')
	OVER (PARTITION BY map, y ORDER BY x ROWS BETWEEN UNBOUNDED PRECEDING AND UNBOUNDED FOLLOWING) AS line
FROM (
	SELECT map.id AS map, down.i AS y, across.i AS x, coalesce(
		(SELECT CASE kind WHEN 'whale' THEN 'W' WHEN 'goal' THEN 'O' WHEN 'coin' THEN '$' WHEN 'flame' THEN '^' ELSE 'o' END
		 FROM thing WHERE thing.map = map.id AND cast(thing.x / 32 AS INTEGER) = across.i AND cast(thing.y / 32 AS INTEGER) = down.i
		 ORDER BY kind = 'bubble', kind = 'flame' LIMIT 1),
		(SELECT iif(kind = 'wall', '#', '=') FROM tile WHERE tile.map = map.id AND tile.x = across.i AND tile.y = down.i),
		' ') AS letter
	FROM map JOIN number AS down ON down.i < map.height JOIN number AS across ON across.i < map.width
)
ORDER BY map, y DESC;

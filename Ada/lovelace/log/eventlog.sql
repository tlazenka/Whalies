-- What happens in the games, one row at a time. log/eventlog.c writes it, and any SQLite can read it:
--
--     sqlite3 events.sqlite "SELECT time, line FROM story"
--
-- One file holds any number of games. Alone, Ada keeps one for herself; A6 keeps one for its whole suite.
-- It takes SQLite 3.35 or later with its JSON functions, which macOS 12 has.

PRAGMA application_id = 1097097548; -- "AdaL"
PRAGMA user_version = 1;

---------------------------------------------------------------------------------------------------- what the games are

-- JSON Schemas with x-ui, a document for each game and one ('event') for a row of the log. A game's document says which
-- events it logs, what they carry, how that is told and shown, and which colours the game brings. The interface is
-- drawn from these rows, so UPDATE changes it, and this puts it back:
--
--     UPDATE ui SET document = shipped
CREATE TABLE ui (
    id       TEXT PRIMARY KEY,                               -- 'event', or a game's name
    document TEXT NOT NULL CHECK (json_valid(document)),     -- as it is now
    shipped  TEXT NOT NULL CHECK (json_valid(shipped))       -- as the program brought it
) WITHOUT ROWID;

-- The games, from their documents
CREATE TABLE game (
    name  TEXT PRIMARY KEY,                                  -- as analytics.game and session.game have it
    title TEXT NOT NULL,
    says  TEXT NOT NULL                                      -- what it is, in a sentence
) WITHOUT ROWID;

-- The events that a game can log, from its document
CREATE TABLE kind (
    game  TEXT NOT NULL REFERENCES game (name),
    event TEXT NOT NULL,
    title TEXT NOT NULL,
    story TEXT NOT NULL,                                     -- a sentence, with {property} for what the event carries
    PRIMARY KEY (game, event)
) WITHOUT ROWID;

CREATE TRIGGER ui_is_new AFTER INSERT ON ui WHEN json_extract(NEW.document, '$."x-ui".kind') = 'game'
BEGIN
    INSERT INTO game (name, title, says)
        VALUES (NEW.id, coalesce(json_extract(NEW.document, '$.title'), NEW.id),
                coalesce(json_extract(NEW.document, '$.description'), ''))
        ON CONFLICT (name) DO UPDATE SET title = excluded.title, says = excluded.says;
    DELETE FROM kind WHERE game = NEW.id;
    INSERT INTO kind (game, event, title, story)
        SELECT NEW.id, event.key, coalesce(json_extract(event.value, '$.title'), event.key),
               coalesce(json_extract(event.value, '$."x-ui".story'), event.key)
        FROM json_each(NEW.document, '$."$defs"') AS event;
END;

CREATE TRIGGER ui_is_changed AFTER UPDATE OF document ON ui
WHEN NEW.document <> OLD.document AND json_extract(NEW.document, '$."x-ui".kind') = 'game'
BEGIN
    UPDATE game SET title = coalesce(json_extract(NEW.document, '$.title'), NEW.id),
                    says = coalesce(json_extract(NEW.document, '$.description'), '')
        WHERE name = NEW.id;
    DELETE FROM kind WHERE game = NEW.id;
    INSERT INTO kind (game, event, title, story)
        SELECT NEW.id, event.key, coalesce(json_extract(event.value, '$.title'), event.key),
               coalesce(json_extract(event.value, '$."x-ui".story'), event.key)
        FROM json_each(NEW.document, '$."$defs"') AS event;
END;

---------------------------------------------------------------------------------------------------- what was played

-- From opening a game to leaving it
CREATE TABLE session (
    id         INTEGER PRIMARY KEY,
    game       TEXT NOT NULL REFERENCES game (name),
    started_at REAL NOT NULL,                                -- seconds since 1970, UTC
    ended_at   REAL,                                         -- NULL while it is being played
    ticks      INTEGER NOT NULL DEFAULT 0                    -- how long it was played: 60 make a second
);

-- What happened. The first four columns are those of AnalyticsStore in llm-Whalies and Muttniks, and mean the same.
CREATE TABLE analytics (
    id          INTEGER PRIMARY KEY,                         -- in this order
    occurred_at REAL NOT NULL,                               -- seconds since 1970, UTC
    event       TEXT NOT NULL,
    properties  TEXT NOT NULL CHECK (json_valid(properties)),
    game        TEXT NOT NULL REFERENCES game (name),
    session     INTEGER NOT NULL REFERENCES session (id),
    tick        INTEGER NOT NULL                             -- of the session
);

CREATE INDEX analytics_by_event ON analytics (game, event);

---------------------------------------------------------------------------------------------------- the same, told

-- The log as sentences
CREATE VIEW story AS
SELECT analytics.id, datetime(analytics.occurred_at, 'unixepoch', 'localtime') AS time, analytics.game,
    (WITH RECURSIVE
        part (n, name, value) AS (
            SELECT row_number() OVER (ORDER BY key), '{' || key || '}',
                   CASE type WHEN 'true' THEN 'yes' WHEN 'false' THEN 'no' ELSE coalesce(atom, 'nothing') END
            FROM json_each(analytics.properties)),
        told (n, line) AS (
            SELECT 0, kind.story
            UNION ALL
            SELECT part.n, replace(told.line, part.name, part.value) FROM told JOIN part ON part.n = told.n + 1)
     SELECT line FROM told ORDER BY n DESC LIMIT 1) AS line
FROM analytics JOIN kind ON kind.game = analytics.game AND kind.event = analytics.event;

-- Everything that an event can carry, with what the interface calls it
CREATE VIEW field AS
SELECT ui.id AS game, event.key AS event, property.key AS name,
    json_extract(property.value, '$.type') AS type,
    coalesce(json_extract(property.value, '$."x-ui".label'), property.key) AS label,
    json_extract(property.value, '$."x-ui".control') AS control,
    json_extract(property.value, '$."x-ui".unit') AS unit,
    json_extract(property.value, '$.description') AS says,
    EXISTS (SELECT 1 FROM json_each(event.value, '$.required') AS needed WHERE needed.value = property.key) AS required
FROM ui, json_each(ui.document, '$."$defs"') AS event, json_each(event.value, '$.properties') AS property
WHERE json_extract(ui.document, '$."x-ui".kind') = 'game';

-- Events that are not as their game's document describes them. This has to be empty.
CREATE VIEW misfit AS
WITH known AS MATERIALIZED (SELECT game, event, name, type, required FROM field)
SELECT analytics.id, analytics.game, analytics.event, property.key AS property,
    CASE WHEN known.name IS NULL THEN 'is not in the document' ELSE 'is ' || property.type || ', not ' || known.type END AS why
FROM analytics JOIN json_each(analytics.properties) AS property
LEFT JOIN known ON known.game = analytics.game AND known.event = analytics.event AND known.name = property.key
WHERE known.name IS NULL OR NOT CASE property.type
    WHEN 'text' THEN known.type = 'string'
    WHEN 'integer' THEN known.type IN ('integer', 'number')
    WHEN 'real' THEN known.type = 'number'
    WHEN 'true' THEN known.type = 'boolean'
    WHEN 'false' THEN known.type = 'boolean'
    ELSE 0 END
UNION ALL
SELECT analytics.id, analytics.game, analytics.event, known.name, 'is missing'
FROM analytics JOIN known ON known.game = analytics.game AND known.event = analytics.event AND known.required
WHERE json_type(analytics.properties, '$."' || known.name || '"') IS NULL
UNION ALL
SELECT analytics.id, analytics.game, analytics.event, NULL, 'is an event that is not in the document'
FROM analytics
WHERE NOT EXISTS (SELECT 1 FROM kind WHERE kind.game = analytics.game AND kind.event = analytics.event);

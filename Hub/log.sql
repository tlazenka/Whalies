-- What a project's log has beside its events. The events are in the tables of the games' own logs: Ada/lovelace/log/eventlog.sql comes first,
-- and log.schema.json is the document that says which events there are. So whatever reads a game's log reads this one as well:
--
--     sqlite3 Ada/potslop.sqlite "SELECT time, line FROM story"
--
-- POTSLOP/SLOP.MD has the rules. The triggers here hold a log to those that are about an event.

-------------------------------------------------------------------------------------------------- the sessions of agents

ALTER TABLE session ADD COLUMN agent TEXT;                   -- who it was; NULL if the developer worked without one
ALTER TABLE session ADD COLUMN url TEXT;                     -- where the agent's session can be read

CREATE UNIQUE INDEX session_of_an_agent ON session (game, url);

------------------------------------------------------------------------------------------------------------- the rules

-- Values that the document doesn't allow for a property: another source than developer and agent, say. misfit has the types.
CREATE VIEW refused AS
SELECT analytics.id, analytics.game, analytics.event, property.key AS property, property.value
FROM analytics JOIN ui ON ui.id = analytics.game, json_each(analytics.properties) AS property,
    json_each(ui.shipped, '$."$defs"."' || analytics.event || '".properties') AS known
WHERE known.key = property.key AND (
    (json_type(known.value, '$.const') IS NOT NULL AND property.value IS NOT json_extract(known.value, '$.const'))
    OR (json_type(known.value, '$.enum') = 'array'
        AND NOT EXISTS (SELECT 1 FROM json_each(known.value, '$.enum') AS allowed WHERE allowed.value = property.value)));

CREATE TRIGGER event_is_as_described AFTER INSERT ON analytics
BEGIN
    SELECT RAISE(ABORT, 'the log has no event of this kind, with these properties')
    WHERE EXISTS (SELECT 1 FROM misfit WHERE misfit.id = NEW.id) OR EXISTS (SELECT 1 FROM refused WHERE refused.id = NEW.id);
END;

CREATE TRIGGER agent_has_a_session AFTER INSERT ON analytics WHEN json_extract(NEW.properties, '$.source') = 'agent'
BEGIN
    SELECT RAISE(ABORT, 'what an agent does needs the address of its session')
    WHERE NOT EXISTS (SELECT 1 FROM session WHERE session.id = NEW.session AND session.url IS NOT NULL);
END;

CREATE TRIGGER event_stays_as_it_is BEFORE UPDATE ON analytics
BEGIN
    SELECT RAISE(ABORT, 'an event is not changed afterwards');
END;

CREATE TRIGGER event_stays BEFORE DELETE ON analytics
BEGIN
    SELECT RAISE(ABORT, 'an event is not taken out again');
END;

--------------------------------------------------------------------------------- what the project is made with, and from

-- The libraries, languages, platforms and tools that it uses, as hub.toml has them
CREATE TABLE uses (
    project TEXT NOT NULL REFERENCES game (name),
    kind    TEXT NOT NULL CHECK (kind IN ('library', 'language', 'platform', 'tool')),
    name    TEXT NOT NULL,
    version TEXT NOT NULL,                                   -- '6.2', or '3.37 or later'
    licence TEXT NOT NULL,                                   -- an SPDX expression: https://spdx.org/licenses
    allowed INTEGER CHECK (allowed IN (0, 1)),               -- NULL while the developer has not settled it
    origin  TEXT CHECK (origin IN ('local', 'platform')),    -- of a library
    url     TEXT NOT NULL,
    PRIMARY KEY (project, kind, name)
) WITHOUT ROWID;

-- Its sources, as project.toml has them: of the assets, and what the work goes by
CREATE TABLE resource (
    project   TEXT NOT NULL REFERENCES game (name),
    id        TEXT NOT NULL,
    kind      TEXT NOT NULL CHECK (kind IN ('asset', 'paper', 'documentation', 'sample code', 'library', 'influence', 'mechanic', 'genre',
                                            'guideline', 'spec')),
    medium    TEXT,                                          -- of an asset: music, art, font, model ...
    title     TEXT NOT NULL,
    author    TEXT,
    year      INTEGER,                                       -- first published; of music, written
    published INTEGER,                                       -- of music, if that was another year
    url       TEXT,
    archive   TEXT,                                          -- an address that lasts: the Internet Archive, a DOI, perma.cc
    basis     TEXT CHECK (basis IN ('free', 'agent', 'developer')),     -- why it may be used
    licence   TEXT,                                          -- an SPDX expression, or 'public domain'
    because   TEXT,                                          -- why it is free, if its age doesn't say so
    paths     TEXT NOT NULL CHECK (json_valid(paths)),       -- where it is in the repository
    says      TEXT NOT NULL,                                 -- what it is to the project
    PRIMARY KEY (project, id)
) WITHOUT ROWID;

-- The files of the sources, in the format of SQLite's archives (https://sqlite.org/sqlar.html), so sqlite3 -A lists them and takes them
-- out. A name is the project, the source and the file. Nothing is compressed: sz is the length of the data.
CREATE TABLE sqlar (
    name  TEXT PRIMARY KEY,
    mode  INT,
    mtime INT,
    sz    INT,
    data  BLOB
);

CREATE VIEW file AS
SELECT resource.project, resource.id AS resource, substr(sqlar.name, length(resource.project) + length(resource.id) + 3) AS name, sqlar.sz AS size, sqlar.data
FROM resource JOIN sqlar ON substr(sqlar.name, 1, length(resource.project) + length(resource.id) + 2) = resource.project || '/' || resource.id || '/';

------------------------------------------------------------------------------------------------- the same, for reading

-- What the developer has added to the game
CREATE VIEW addition AS
SELECT analytics.id, analytics.game AS project, datetime(analytics.occurred_at, 'unixepoch') AS time,
    json_extract(analytics.properties, '$.kind') AS kind, json_extract(analytics.properties, '$.name') AS name,
    json_extract(analytics.properties, '$.says') AS says, json_extract(analytics.properties, '$.resource') AS resource, session.url
FROM analytics JOIN session ON session.id = analytics.session WHERE analytics.event = 'addition';

-- What agents have suggested, and what the developer has decided: NULL while that is open
CREATE VIEW suggestion AS
SELECT analytics.id, analytics.game AS project, datetime(analytics.occurred_at, 'unixepoch') AS time,
    json_extract(analytics.properties, '$.resource') AS resource, json_extract(analytics.properties, '$.effect') AS effect,
    json_extract(analytics.properties, '$.about') AS about, json_extract(analytics.properties, '$.says') AS says,
    (SELECT json_extract(decision.properties, '$.taken') FROM analytics AS decision
     WHERE decision.event = 'decision' AND decision.game = analytics.game AND decision.occurred_at >= analytics.occurred_at
         AND json_extract(decision.properties, '$.resource') = json_extract(analytics.properties, '$.resource')
     ORDER BY decision.occurred_at DESC LIMIT 1) AS taken
FROM analytics WHERE analytics.event = 'suggestion';

-- Countee Cullen's shelf, as it is in Postgres.
--
-- Nobody needs this to play. His desk has the shelf in SQLite, and says beside a question what it is in Postgres. Here are the tables that
-- it means then: the same as in shelf.c and proof.c, with the same names and the same columns. What is different is the index. Here it is
-- a column of the lines themselves.
--
-- `make test-postgres` makes a database of it for a moment, puts the shelf there, and asks both the same. It is for Postgres 16 and later.

-- A text as SQLite's index takes it apart: without accents, which are letters of their own after normalize(), and with nothing that holds
-- two words together. Postgres by itself would have to-day there three times: as a whole, and as to, and as day.
CREATE FUNCTION bare(line text) RETURNS text LANGUAGE sql IMMUTABLE
    AS $$ SELECT translate(regexp_replace(normalize(line, NFD), '[\u0300-\u036f]', '', 'g'), '-.', '  ') $$;

CREATE TABLE book (                                 -- The books, and the edition that each text is from.
    title   text PRIMARY KEY,
    who     text NOT NULL,
    year    integer,
    printed text NOT NULL,
    text    text NOT NULL
);

CREATE TABLE shelf (                                -- What is on the shelf: a row for each poem and each essay.
    who     text NOT NULL,
    title   text NOT NULL,
    year    integer,
    kind    text NOT NULL CHECK (kind IN ('poem', 'prose')),
    book    text NOT NULL REFERENCES book (title),
    note    text,
    lines   integer NOT NULL,
    PRIMARY KEY (who, title)
);

CREATE TABLE line_ (                                -- All of the lines, with what the index needs.
    id      integer PRIMARY KEY,
    who     text NOT NULL,
    title   text NOT NULL,
    part    integer NOT NULL,
    n       integer NOT NULL,
    indent  integer NOT NULL,
    text    text NOT NULL,
    words   tsvector GENERATED ALWAYS AS (to_tsvector('simple', bare(text))) STORED,
    stems   tsvector GENERATED ALWAYS AS (to_tsvector('english', bare(text))) STORED,
    UNIQUE (who, title, n)
);
CREATE INDEX line_words ON line_ USING gin (words);
CREATE INDEX line_stems ON line_ USING gin (stems);

CREATE VIEW line AS SELECT id, who, title, part, n, indent, text FROM line_;

-- MATCH asks a table by its own name, so here the column has it as well: word @@ to_tsquery('simple', 'art')
CREATE VIEW word AS SELECT text, who, title, words AS word FROM line_;
CREATE VIEW stem AS SELECT text, who, title, stems AS stem FROM line_;

CREATE TABLE page (                                 -- By whole poems. A title has the weight A, and a text has none, which is D.
    title   text NOT NULL,
    text    text NOT NULL,
    who     text NOT NULL,
    page    tsvector GENERATED ALWAYS AS (setweight(to_tsvector('simple', bare(title)), 'A') || to_tsvector('simple', bare(text))) STORED
);
CREATE INDEX page_page ON page USING gin (page);

-- What the index consists of. Here places are counted from 1, and there from 0.
CREATE VIEW entry AS
SELECT lexeme AS term, id AS doc, 'text' AS col, place - 1 AS "offset"
FROM line_, unnest(words), unnest(positions) AS place;

CREATE TABLE printing (                             -- Each time that the poem Heritage was printed.
    id      integer PRIMARY KEY,
    year    integer NOT NULL,
    who     text NOT NULL,
    book    text NOT NULL,
    title   text NOT NULL
);

CREATE TABLE change (                               -- What was another line, or stood somewhere else, than in the printing before.
    id       integer PRIMARY KEY,
    printing integer NOT NULL REFERENCES printing (id),
    line     integer NOT NULL,
    place    integer,
    text     text
);

CREATE TABLE proof (                                -- The first sheet from the printer. It can be written on.
    line    integer PRIMARY KEY,
    version integer NOT NULL DEFAULT 1,
    text    text NOT NULL
);

CREATE TABLE correction (                           -- What was written on it one evening, and before that by the printer.
    id      integer PRIMARY KEY,
    reader  text NOT NULL,
    line    integer NOT NULL,
    seen    integer NOT NULL,
    text    text NOT NULL
);

CREATE VIEW clash AS                                -- Where somebody has written over what they hadn't seen.
WITH numbered AS (SELECT *, row_number() OVER (PARTITION BY line ORDER BY id) AS version FROM correction)
SELECT mine.id, mine.line, was.text AS was, mine.text AS mine, yours.text AS yours
FROM numbered AS mine
JOIN numbered AS was ON was.line = mine.line AND was.version = mine.seen
JOIN numbered AS yours ON yours.line = mine.line AND yours.version = mine.version - 1
WHERE mine.seen < mine.version - 1;

CREATE TABLE reading (                              -- Where two versions of a line stay, both are here.
    title   text NOT NULL,
    line    integer NOT NULL,
    reader  text NOT NULL,
    text    text NOT NULL,
    PRIMARY KEY (title, line, reader)
);

CREATE TABLE answer (                               -- Which line answers which. A pair is here once, whoever says it.
    line    integer NOT NULL REFERENCES line_ (id),
    answers integer NOT NULL REFERENCES line_ (id),
    reader  text NOT NULL,
    PRIMARY KEY (line, answers)
);

CREATE TABLE tune (                                 -- The pieces of music that are here.
    title   text PRIMARY KEY,
    who     text,
    year    integer,
    key     text NOT NULL,
    bars    integer NOT NULL,
    seconds double precision NOT NULL
);

CREATE TABLE note (                                 -- Every note of them.
    id      integer PRIMARY KEY,
    tune    text NOT NULL REFERENCES tune (title),
    voice   text NOT NULL,
    bar     integer NOT NULL,
    beat    double precision NOT NULL,
    at      double precision NOT NULL,
    lasts   double precision NOT NULL,
    pitch   integer NOT NULL,
    name    text NOT NULL,
    loud    integer NOT NULL
);

CREATE TABLE part (                                 -- Each voice as one line of notes.
    id      integer PRIMARY KEY,                    -- one more for each note. From one voice to the next it is ten more.
    note    integer NOT NULL REFERENCES note (id),  -- the highest of those that are struck at once
    tune    text NOT NULL REFERENCES tune (title),
    voice   text NOT NULL,
    bar     integer NOT NULL,
    beat    double precision NOT NULL,
    at      double precision NOT NULL,
    pitch   integer NOT NULL,
    name    text NOT NULL,
    step    integer                                 -- from the note before, in half steps. NULL for the first.
);

CREATE TABLE chord (                                -- What the accompaniment comes to, beat by beat.
    id      integer PRIMARY KEY,
    tune    text NOT NULL REFERENCES tune (title),
    bar     integer NOT NULL,
    beat    double precision NOT NULL,
    at      double precision NOT NULL,
    name    text,
    root    text,
    kind    text,
    bass    text NOT NULL,
    degree  text
);

-- What follows each note: the steps have the weight A, and the names have none, which is D. Before the first of either is a word more,
-- so that somebody can ask for what a text begins with. SQLite has ^ for that.
CREATE TABLE melody (
    steps   text,
    names   text,
    tune    text NOT NULL,
    voice   text NOT NULL,
    bar     integer NOT NULL,
    beat    double precision NOT NULL,
    melody  tsvector GENERATED ALWAYS AS (setweight(to_tsvector('simple', 'here ' || coalesce(steps, '')), 'A') || to_tsvector('simple', 'here ' || coalesce(names, ''))) STORED
);
CREATE INDEX melody_melody ON melody USING gin (melody);

CREATE TABLE analytics (                            -- What has happened. Every row is an event.
    id          integer PRIMARY KEY,
    occurred_at numeric NOT NULL,                   -- seconds since 1970
    event       text NOT NULL,
    properties  jsonb NOT NULL,
    game        text NOT NULL,
    session     integer NOT NULL,
    tick        integer NOT NULL
);

CREATE VIEW search AS                               -- What has been looked for, and by whom.
SELECT id, session, tick,
    coalesce((SELECT came.properties ->> 'reader' FROM analytics AS came
              WHERE came.game = 'cullen' AND came.event = 'reader_came' AND came.session = analytics.session), 'you') AS reader,
    properties ->> 'words' AS words,
    coalesce(properties ->> 'asked', '') AS asked,
    (properties ->> 'found')::integer AS found
FROM analytics WHERE game = 'cullen' AND event = 'searched';

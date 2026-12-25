-- Puts every life into the table that WhaleyCore's SQLiteRunHistory reads (Sources/WhaleyCore/RunHistory.swift), so that it can
-- open this file: a JSON document each, as the iPad app wrote them, with the whale every tenth of a second, the finger and what
-- happened. A recording of the original has no date, and gets the first day of 1970.
CREATE TABLE IF NOT EXISTS recorded_run (
	id TEXT PRIMARY KEY,
	level INTEGER NOT NULL,
	ended_at REAL NOT NULL,
	payload BLOB NOT NULL
);

WITH one AS (
	SELECT life.*, level, coalesce(date, '1970-01-01 00:00:00') AS begun, printf('%016X', digest) AS digest
	FROM life JOIN run ON run.id = life.run JOIN map ON map.id = life.map JOIN frame ON frame.run = life.run AND frame.refresh =
		(SELECT max(refresh) FROM frame WHERE frame.run = life.run AND frame.refresh <= life.ended)
), finger AS (       -- where it goes up is where it was before
	SELECT run, n, refresh, kind, coalesce(x, lag(x) OVER one_run) AS x, coalesce(y, lag(y) OVER one_run) AS y
	FROM input WHERE kind IN ('began', 'moved', 'ended', 'cancelled') WINDOW one_run AS (PARTITION BY run ORDER BY n)
), seen AS (         -- every tenth of a second, and for the last time
	SELECT run, life, tick, x, y, 0 AS dead FROM frame
	WHERE tick % 6 = 0 AND NOT EXISTS (SELECT 1 FROM event WHERE event.run = frame.run AND event.life = frame.life
	                                   AND kind = 'died' AND event.refresh <= frame.refresh)
	UNION SELECT run, life, tick, x, y, 1 FROM event WHERE kind = 'died'
)
INSERT OR IGNORE INTO recorded_run (id, level, ended_at, payload)
SELECT id, level, strftime('%s', begun) + ended / 60.0, json_object('id', id, 'level', level,
	'startedAt', strftime('%Y-%m-%dT%H:%M:%SZ', begun, (started / 60) || ' seconds'),
	'endedAt', strftime('%Y-%m-%dT%H:%M:%SZ', begun, (ended / 60) || ' seconds'),
	'samples', json(samples), 'inputs', json(inputs), 'gameplayEvents', json(events))
FROM (
	-- a UUID that is the same whenever this is asked, and another one in another file
	SELECT level, begun, started, ended, substr(digest, 1, 8) || '-' || substr(digest, 9, 4) || '-4' || substr(digest, 14, 3)
			|| printf('-8%03X-%012X', one.id % 4096, one.run) AS id,
		(SELECT json_group_array(json_object('time', tick / 60.0, 'x', x, 'y', y, 'dead', json(iif(dead, 'true', 'false'))))
		 FROM (SELECT * FROM seen WHERE seen.run = one.run AND life = one.id ORDER BY tick)) AS samples,
		(SELECT json_group_array(json_object('time', (refresh - started) / 60.0, 'phase', kind, 'x', x, 'y', y))
		 FROM (SELECT * FROM finger WHERE finger.run = one.run AND refresh BETWEEN started AND ended ORDER BY n)) AS inputs,
		(SELECT json_group_array(json_object('time', tick / 60.0, 'action', kind, 'x', x, 'y', y, 'objectID', cast(thing AS TEXT)))
		 FROM (SELECT * FROM event WHERE event.run = one.run AND life = one.id
		       AND kind IN ('bubbleCreated', 'bubbleExpanded', 'bubbleCollision', 'bubbleBounce', 'coinCollected', 'levelCompleted')
		       ORDER BY n)) AS events
	FROM one
);

SELECT count(*) AS lives, sum(length(payload)) / 1000 AS kilobytes FROM recorded_run;

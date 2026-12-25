-- Do the flames that take turns keep to the rule that the model in Idris/src/Whale/World.idr has for them? They do, but by one tick
-- later whenever the level has been paused: then its clock goes on with a frame that takes no time. This leaves out runs in which
-- iOS has interrupted the game, and what comes after the goal.
WITH turns AS (
	SELECT turn.run, turn.life, burns, tick, lit, row_number() OVER one_kind / 2 AS pair,      -- the 0th has only begun
		(SELECT count(*) FROM event WHERE event.run = turn.run AND event.life = turn.life AND kind = 'resumed'
		 AND event.refresh <= turn.refresh) AS pauses
	FROM turn JOIN frame ON frame.run = turn.run AND frame.refresh = turn.refresh
	WHERE NOT EXISTS (SELECT 1 FROM input WHERE input.run = turn.run AND kind = 'resign')
		AND NOT EXISTS (SELECT 1 FROM event WHERE event.run = turn.run AND event.life = turn.life AND kind = 'levelCompleted'
		                AND event.refresh <= turn.refresh)
	WINDOW one_kind AS (PARTITION BY turn.run, turn.life, burns ORDER BY turn.refresh)
)
SELECT pauses, tick - pair * 240 - CASE burns WHEN 'odd' THEN iif(lit, 15 + (pair > 0), -119) ELSE iif(lit, 136, 1) END AS ticks_late,
	count(*) AS turns, count(DISTINCT run) AS runs
FROM turns
GROUP BY 1, 2 ORDER BY 1, 2;

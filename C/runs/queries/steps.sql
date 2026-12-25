-- What a program gets that is to learn the game from what others have played: how it was after each refresh of run ?1, or of all
-- runs, what the finger did then, and how it was after the next one. The rest of what is there is in scene.
WITH touch AS (       -- the last one between two refreshes, if there is one
	SELECT run, refresh, kind, x, y, max(n) FROM input
	WHERE kind IN ('began', 'moved', 'ended', 'cancelled') GROUP BY run, refresh
)
SELECT now.run, now.refresh, level, now.tick, now.x, now.y, now.air,
	touch.kind AS finger, touch.x AS finger_x, touch.y AS finger_y,
	next.x - now.x AS dx, next.y - now.y AS dy, next.air AS next_air,
	(SELECT group_concat(kind, ' ') FROM event WHERE event.run = now.run AND event.refresh = next.refresh
	 AND kind IN ('coinCollected', 'died', 'levelCompleted')) AS comes
FROM frame AS now JOIN frame AS next ON next.run = now.run AND next.refresh = now.refresh + 1 AND next.life = now.life
	JOIN life ON life.run = now.run AND life.id = now.life JOIN map ON map.id = life.map
	LEFT JOIN touch ON touch.run = now.run AND touch.refresh = now.refresh
WHERE ?1 IS NULL OR now.run = ?1;

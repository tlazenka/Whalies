-- Who has got to the goal, the quickest first. The time is that of the level's own clock.
SELECT level, map.screen, player || coalesce(', with ' || guard, '') AS player,
	printf('%d:%04.1f', tick / 3600, tick % 3600 / 60.0) AS time,
	(SELECT count(*) FROM event AS e WHERE e.run = event.run AND e.life = event.life AND e.kind = 'bubbleBounce') AS jumps,
	(SELECT count(*) FROM event AS e WHERE e.run = event.run AND e.life = event.life AND e.kind = 'coinCollected') AS coins,
	event.run
FROM event JOIN run ON run.id = event.run JOIN life ON life.run = event.run AND life.id = event.life JOIN map ON map.id = life.map
WHERE event.kind = 'levelCompleted'
ORDER BY level, map.screen, tick;

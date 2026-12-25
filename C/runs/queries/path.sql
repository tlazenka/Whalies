-- The way that a whale has gone, on the map of its level: life ?2 of run ?1, or the longest one of that. Where its middle has
-- been there is a dot, where it jumped off a bubble a star, where it took a coin a +, and where it died an X. $ and ^ are the
-- other coins and the flames, W and O where the level begins and ends.
WITH RECURSIVE way AS (
	SELECT life.*, width, height FROM life JOIN map ON map.id = life.map
	WHERE run = ?1 AND (?2 IS NULL OR life.id = ?2) ORDER BY ended - started DESC LIMIT 1
), number (i) AS (
	SELECT 0 UNION ALL SELECT i + 1 FROM number WHERE i < (SELECT max(width, height) FROM way) - 1
), letter AS (
	SELECT cast(x / 32 AS INTEGER) AS x, cast(y / 32 AS INTEGER) AS y, substr('^$.*+OWX', max(rank), 1) AS c
	FROM (
		SELECT x, y, CASE kind WHEN 'whale' THEN 7 WHEN 'goal' THEN 6 WHEN 'coin' THEN 2 ELSE 1 END AS rank
		FROM thing WHERE map = (SELECT map FROM way) AND kind <> 'bubble'
		UNION ALL
		SELECT frame.x, frame.y, 3
		FROM way JOIN frame ON frame.run = way.run AND frame.refresh BETWEEN started AND ended AND frame.life = way.id
		UNION ALL
		SELECT x, y, CASE kind WHEN 'died' THEN 8 WHEN 'coinCollected' THEN 5 ELSE 4 END
		FROM way JOIN event ON event.run = way.run AND event.life = way.id AND kind IN ('died', 'coinCollected', 'bubbleBounce')
	)
	GROUP BY 1, 2
)
SELECT line FROM (
	SELECT DISTINCT up.i AS row, group_concat(coalesce(
		(SELECT c FROM letter WHERE letter.x = across.i AND letter.y = up.i),
		(SELECT iif(kind = 'wall', '#', '=') FROM tile WHERE tile.map = way.map AND tile.x = across.i AND tile.y = up.i), ' '), '')
		OVER (PARTITION BY up.i ORDER BY across.i ROWS BETWEEN UNBOUNDED PRECEDING AND UNBOUNDED FOLLOWING) AS line
	FROM way JOIN number AS up ON up.i < height JOIN number AS across ON across.i < width
)
ORDER BY row DESC;

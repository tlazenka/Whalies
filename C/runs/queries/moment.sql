-- What was there after refresh ?2 of run ?1, in letters: # wall, = ground, W the whale, O the goal, $ a coin, o a bubble, @ one
-- that is held, ^ a flame, and ' where one isn't burning. It is what is around the whale, 19 rows of 77 at most.
WITH RECURSIVE at AS (
	SELECT frame.*, life.map, width, height
	FROM frame JOIN life ON life.run = frame.run AND life.id = frame.life JOIN map ON map.id = life.map
	WHERE frame.run = ?1 AND refresh = ?2
), number (i) AS (
	SELECT 0 UNION ALL SELECT i + 1 FROM number WHERE i < (SELECT max(width, height) FROM at) - 1
), letter AS (
	SELECT cast(x / 32 AS INTEGER) AS x, cast(y / 32 AS INTEGER) AS y,
		CASE kind WHEN 'whale' THEN 'W' WHEN 'goal' THEN 'O' WHEN 'coin' THEN '$' WHEN 'flame' THEN '^'
			ELSE iif(state = 'held', '@', 'o') END AS c,
		CASE kind WHEN 'whale' THEN 1 WHEN 'goal' THEN 2 WHEN 'coin' THEN 3 WHEN 'flame' THEN 5 ELSE 4 END AS rank
	FROM scene WHERE run = ?1 AND refresh = ?2
	UNION ALL
	SELECT cast(thing.x / 32 AS INTEGER), cast(thing.y / 32 AS INTEGER), '''', 6
	FROM at JOIN thing ON thing.map = at.map AND kind = 'flame'
	UNION ALL
	SELECT tile.x, tile.y, iif(kind = 'wall', '#', '='), 7 FROM at JOIN tile ON tile.map = at.map
)
SELECT line FROM (
	SELECT DISTINCT up.i AS row, group_concat(
		coalesce((SELECT c FROM letter WHERE letter.x = across.i AND letter.y = up.i ORDER BY rank LIMIT 1), ' '), '')
		OVER (PARTITION BY up.i ORDER BY across.i ROWS BETWEEN UNBOUNDED PRECEDING AND UNBOUNDED FOLLOWING) AS line
	FROM at JOIN number AS up ON up.i < height AND abs(up.i - cast(at.y / 32 AS INTEGER)) < 10
		JOIN number AS across ON across.i < width AND abs(across.i - cast(at.x / 32 AS INTEGER)) < 39
)
ORDER BY row DESC;

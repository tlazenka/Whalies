-- Is a whale ever in a wall? Idris/src/Whale/Moves.idr proves that it never is, so there must be no answer.
--
-- A whale is as large as a tile, and covers up to four.
SELECT frame.run, refresh, level, tile.x AS across, tile.y AS up
FROM frame JOIN life ON life.run = frame.run AND life.id = frame.life JOIN map ON map.id = life.map
	JOIN tile ON tile.map = map.id AND tile.kind = 'wall'
		AND tile.x IN (cast((frame.x - 16) / 32 AS INTEGER), cast((frame.x + 15) / 32 AS INTEGER))
		AND tile.y IN (cast((frame.y - 16) / 32 AS INTEGER), cast((frame.y + 15) / 32 AS INTEGER));

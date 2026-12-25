-- Which flames burn whales, where in the map they are, and how many of those whales had somebody who looked after them
SELECT level, thing.id AS flame, cast(thing.x / 32 AS INTEGER) AS across, cast(thing.y / 32 AS INTEGER) AS up, burns,
	count(*) - count(guard) AS alone, count(guard) AS guarded
FROM event JOIN run ON run.id = event.run JOIN life ON life.run = event.run AND life.id = event.life JOIN map ON map.id = life.map
	JOIN thing ON thing.map = map.id AND thing.kind = 'flame' AND thing.id = event.thing
WHERE event.kind = 'died'
GROUP BY map.id, thing.id
ORDER BY count(*) DESC, level, flame;

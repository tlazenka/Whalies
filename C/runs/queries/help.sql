-- What a guard has done for each player: how long the whale has lived and how it ended; how many presses there were, how many of
-- them got through, and how many refreshes half of these and 90% of them had to wait at most; how often the guard has pressed by
-- itself, and how often it has let go while the player still pressed.
WITH granted AS (     -- which press that was: the last one, when the player's finger was in that place, as Idris has been told of it
	SELECT run, refresh, (SELECT max(n) FROM wish WHERE wish.run = input.run AND wish.refresh <= input.refresh
	                      AND abs(wish.x - input.x) < 0.01 AND abs(wish.y - input.y) < 0.01) AS wished
	FROM input JOIN run ON run.id = input.run WHERE guard IS NOT NULL AND kind = 'began' AND who IS NULL
), waited AS (
	SELECT run, refresh - (SELECT refresh FROM wish WHERE wish.run = granted.run AND kind = 'began' AND n <= wished
	                       ORDER BY n DESC LIMIT 1) AS so_long
	FROM granted
), placed AS (
	SELECT run, so_long, row_number() OVER (PARTITION BY run ORDER BY so_long) AS place,
		count(*) OVER (PARTITION BY run) AS all_of_them
	FROM waited
), finger AS (
	SELECT run, refresh, kind, who, lag(who) OVER one_run AS before, lead(refresh) OVER one_run AS next
	FROM input WHERE kind <> 'moved' WINDOW one_run AS (PARTITION BY run ORDER BY n)
)
SELECT id AS run, start_level AS level, player, printf('%d:%02d', refreshes / 3600, refreshes / 60 % 60) AS time,
	coalesce((SELECT group_concat(how, ', ') FROM life WHERE life.run = run.id), 'alive') AS end,
	(SELECT count(*) FROM wish WHERE wish.run = run.id AND kind = 'began') AS presses,
	(SELECT count(*) FROM placed WHERE placed.run = run.id) AS through,
	(SELECT min(so_long) FROM placed WHERE placed.run = run.id AND place * 2 >= all_of_them) AS half,
	(SELECT min(so_long) FROM placed WHERE placed.run = run.id AND place * 10 >= all_of_them * 9) AS most,
	(SELECT count(*) FROM finger WHERE finger.run = run.id AND kind = 'began' AND who = guard) AS own,
	(SELECT count(*) FROM finger WHERE finger.run = run.id AND kind = 'ended' AND who = guard AND before IS NULL
	 AND next IS NOT refresh AND NOT EXISTS
	     (SELECT 1 FROM wish WHERE wish.run = run.id AND kind = 'ended' AND wish.refresh <= finger.refresh AND n >
	      (SELECT max(wished) FROM granted WHERE granted.run = run.id AND granted.refresh <= finger.refresh))) AS let_go
FROM run
WHERE guard IS NOT NULL
ORDER BY level, player, run;

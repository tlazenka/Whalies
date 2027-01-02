-- One log after the other is attached as "log", and self says whose it is. Here is what it doesn't have as the toml files say it, and what
-- else isn't as POTSLOP/SLOP.MD says.

-- The document that a log has about itself: log.schema.json, with the title of the project
CREATE TEMP VIEW described AS
SELECT project.name AS project, json_set(schema.json, '$.title', project.title, '$.description', project.says) AS document
FROM project JOIN schema ON schema.kind = 'log' WHERE project.name = (SELECT project FROM self);

CREATE TEMP VIEW wanted AS
SELECT used.project, component.kind, component.name, component.version, component.licence, component.allowed, component.origin, component.url
FROM used JOIN component ON component.kind = used.kind AND component.name = used.name WHERE used.project = (SELECT project FROM self);

CREATE TEMP VIEW wanted_source AS
SELECT project, id, kind, medium, title, author, year, published, url, archive, basis, licence, because, json(paths) AS paths, says
FROM source WHERE project = (SELECT project FROM self);

-- What becomes an event
CREATE TEMP VIEW difference AS
SELECT 'dependency' AS event, CASE WHEN old.name IS NULL THEN 'added' ELSE 'changed' END AS change, new.kind, new.name, new.version AS detail
FROM wanted AS new LEFT JOIN log.uses AS old ON old.project = new.project AND old.kind = new.kind AND old.name = new.name
WHERE old.version IS NOT new.version OR old.licence IS NOT new.licence OR old.origin IS NOT new.origin OR old.url IS NOT new.url
UNION ALL
SELECT 'dependency', 'removed', old.kind, old.name, old.version FROM log.uses AS old
WHERE old.project = (SELECT project FROM self) AND NOT EXISTS (SELECT 1 FROM wanted WHERE wanted.kind = old.kind AND wanted.name = old.name)
UNION ALL
SELECT 'resource', CASE WHEN old.id IS NULL THEN 'added' ELSE 'changed' END, new.kind, new.id, new.title
FROM wanted_source AS new LEFT JOIN log.resource AS old ON old.project = new.project AND old.id = new.id
WHERE old.id IS NULL OR NOT EXISTS (SELECT old.kind, old.medium, old.title, old.author, old.year, old.published, old.url, old.archive, old.basis, old.licence, old.because, old.paths, old.says
    INTERSECT SELECT new.kind, new.medium, new.title, new.author, new.year, new.published, new.url, new.archive, new.basis, new.licence, new.because, new.paths, new.says)
UNION ALL
SELECT 'resource', 'removed', old.kind, old.id, old.title FROM log.resource AS old
WHERE old.project = (SELECT project FROM self) AND NOT EXISTS (SELECT 1 FROM wanted_source WHERE wanted_source.id = old.id);

-- What is brought up to date without one
CREATE TEMP VIEW behind AS
SELECT 'the document' AS what FROM described WHERE document IS NOT (SELECT shipped FROM log.ui WHERE ui.id = described.project)
UNION ALL
SELECT wanted.name || ', which has been settled' FROM wanted JOIN log.uses USING (project, kind, name) WHERE wanted.allowed IS NOT uses.allowed
UNION ALL
SELECT kept.path FROM kept LEFT JOIN log.sqlar USING (name) WHERE kept.project = (SELECT project FROM self) AND kept.here AND data_of(kept.path) IS NOT sqlar.data
UNION ALL
SELECT sqlar.name FROM log.sqlar WHERE NOT EXISTS (SELECT 1 FROM kept WHERE kept.name = sqlar.name AND kept.project = (SELECT project FROM self));

CREATE TEMP VIEW broken_log AS
SELECT 6 AS rule, self.project, 'the log is behind the toml files in ' || (count.n) || ' places: hub sync' AS what, 0 AS open
FROM self, (SELECT (SELECT count(*) FROM difference) + (SELECT count(*) FROM behind) AS n) AS count WHERE count.n
UNION ALL
SELECT 9, addition.project, 'the ' || addition.kind || ' ' || addition.name || ' is from ' || addition.resource || ', which is no source of the project', 0
FROM log.addition WHERE addition.resource IS NOT NULL AND NOT EXISTS (SELECT 1 FROM log.resource WHERE resource.id = addition.resource)
    AND NOT EXISTS (SELECT 1 FROM log.analytics AS removal WHERE removal.event = 'removal' AND removal.id > addition.id
        AND json_extract(removal.properties, '$.kind') = addition.kind AND json_extract(removal.properties, '$.name') = addition.name)
UNION ALL
SELECT 10, self.project, 'the log does not keep its events: it has no trigger ' || needed.name, 0
FROM self, (SELECT 'event_stays' AS name UNION ALL SELECT 'event_stays_as_it_is') AS needed
WHERE NOT EXISTS (SELECT 1 FROM log.sqlite_master AS here WHERE here.type = 'trigger' AND here.name = needed.name)
UNION ALL
SELECT 16, kept.project, kept.path || ', of ' || kept.resource || ', is to be in the log, and is not there: hub put', 0
FROM kept WHERE kept.project = (SELECT project FROM self) AND NOT kept.here AND NOT EXISTS (SELECT 1 FROM log.sqlar WHERE sqlar.name = kept.name)
UNION ALL
SELECT 20, suggestion.project, 'nothing is decided yet: ' || suggestion.resource || ' ' || suggestion.effect || ' ' || suggestion.about, 1
FROM log.suggestion WHERE suggestion.taken IS NULL
    AND NOT EXISTS (SELECT 1 FROM log.suggestion AS later WHERE later.id > suggestion.id AND later.resource = suggestion.resource
        -- the same thing is meant even if the project, and its folder with it, had another name then
        AND later.effect = suggestion.effect AND replace(later.about, later.project, '') = replace(suggestion.about, suggestion.project, ''));

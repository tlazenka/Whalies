-- What the toml files say, as tables, and what is not as POTSLOP/SLOP.MD says. hub.c has put the files into doc and node, and the names of all files in
-- the repository into listed, with the pages that they name in mention. It also brings these functions: is_there(path); text_of(path) and
-- data_of(path), NULL if there is no such file; sha256(data); licence_allowed(expression), NULL if the developer has not settled it; and REGEXP.
--
--     hub sql "SELECT * FROM component"

------------------------------------------------------------------------------------------------------- the schemas are kept to

-- Every part of a toml file, with the part of the schema that it has to be like. rule is NULL where the schema knows nothing of the kind.
CREATE VIEW part AS
WITH RECURSIVE found (doc, id, place, rule) AS (
    SELECT node.doc, node.id, '', '$' FROM node WHERE node.parent IS NULL
    UNION ALL
    SELECT found.doc, node.id,
        CASE WHEN typeof(node.key) = 'integer' THEN found.place || '[' || node.key || ']' ELSE ltrim(found.place || '.' || node.key, '.') END,
        CASE WHEN typeof(node.key) = 'integer' THEN found.rule || '.items'
             WHEN json_type(schema.json, found.rule || '.properties."' || node.key || '"') = 'object' THEN found.rule || '.properties."' || node.key || '"'
             WHEN json_type(schema.json, found.rule || '.additionalProperties') = 'object' THEN found.rule || '.additionalProperties' END
    FROM found JOIN node ON node.doc = found.doc AND node.parent = found.id JOIN doc ON doc.name = found.doc JOIN schema ON schema.kind = doc.kind
    WHERE found.rule IS NOT NULL)
SELECT found.doc, found.place, node.type, node.atom, node.value, json_extract(schema.json, found.rule) AS rule
FROM found JOIN node ON node.doc = found.doc AND node.id = found.id JOIN doc ON doc.name = found.doc JOIN schema ON schema.kind = doc.kind;

CREATE VIEW unfit AS
WITH known AS MATERIALIZED (SELECT doc, place, type, atom, value, rule FROM part)
SELECT doc, place, 'is not a key that the schema has' AS why FROM known WHERE rule IS NULL
UNION ALL
SELECT doc, place, 'has to be of the type ' || json_extract(rule, '$.type')
FROM known WHERE rule IS NOT NULL AND NOT CASE json_extract(rule, '$.type')
    WHEN 'string' THEN type = 'text' WHEN 'integer' THEN type = 'integer' WHEN 'number' THEN type IN ('integer', 'real')
    WHEN 'boolean' THEN type IN ('true', 'false') ELSE type = json_extract(rule, '$.type') END
UNION ALL
SELECT doc, place, 'is ' || atom || ', and has to be one of ' || (SELECT group_concat(value, ', ') FROM json_each(rule, '$.enum'))
FROM known WHERE json_type(rule, '$.enum') = 'array' AND NOT EXISTS (SELECT 1 FROM json_each(rule, '$.enum') AS one WHERE one.value = known.atom)
UNION ALL
SELECT doc, place, 'is ' || atom || ', which is not like ' || json_extract(rule, '$.pattern')
FROM known WHERE json_type(rule, '$.pattern') = 'text' AND type = 'text' AND NOT atom REGEXP json_extract(rule, '$.pattern')
UNION ALL
SELECT doc, ltrim(place || '.' || needed.value, '.'), 'is missing'
FROM known, json_each(rule, '$.required') AS needed WHERE known.type = 'object' AND json_type(known.value, '$."' || needed.value || '"') IS NULL;

-- Words of JSON Schema in the schemas of the toml files that nothing above looks at. They would be no use, so there must not be any.
CREATE VIEW unknown_word AS
SELECT DISTINCT schema.kind, word.key AS word
FROM schema, json_tree(schema.json) AS word, json_tree(schema.json) AS holder LEFT JOIN json_tree(schema.json) AS above ON above.id = holder.parent
WHERE schema.kind <> 'log' AND holder.id = word.parent AND holder.type = 'object'
    AND (holder.parent IS NULL OR holder.key IN ('items', 'additionalProperties') OR above.key IN ('properties', '$defs'))
    AND word.key NOT IN ('$schema', '$id', '$defs', 'title', 'description', 'type', 'properties', 'additionalProperties', 'required', 'items', 'enum', 'pattern');

------------------------------------------------------------------------------------------------------- what the files say

CREATE VIEW project AS
SELECT name, json_extract(json, '$.title') AS title, json_extract(json, '$.says') AS says FROM doc WHERE kind = 'project';

-- Languages and platforms are allowed one by one, libraries by their licence, and a tool only builds or tests.
CREATE VIEW component AS
SELECT kind.value AS kind, one.key AS name,
    coalesce(json_extract(one.value, '$.version'), json_extract(one.value, '$.oldest') || ' or later', 'any') AS version,
    coalesce(json_extract(one.value, '$.version'), json_extract(one.value, '$.oldest')) AS number,
    json_extract(one.value, '$.licence') AS licence,
    coalesce(json_extract(one.value, '$.allowed'),
        CASE kind.value WHEN 'library' THEN licence_allowed(json_extract(one.value, '$.licence')) WHEN 'tool' THEN 1 END) AS allowed,
    json_extract(one.value, '$.from') AS origin, json_extract(one.value, '$.url') AS url,
    json_extract(one.value, '$.macOS') AS macOS, json_extract(one.value, '$.Ubuntu') AS Ubuntu, one.value AS json
FROM doc, json_each('["library", "language", "platform", "tool"]') AS kind, json_each(doc.json, '$.' || kind.value) AS one
WHERE doc.kind = 'hub';

-- What Homebrew installs by hub.toml, which says "brew install" and the names after it, and what it installs by the Brewfile
CREATE VIEW brewed AS
SELECT component.name, word.value AS formula
FROM component, json_each('["' || replace(substr(component.macOS, instr(component.macOS, 'brew install ') + 13), ' ', '","') || '"]') AS word
WHERE instr(component.macOS, 'brew install ');

CREATE VIEW in_brewfile AS
SELECT substr(line.value, 7, instr(substr(line.value, 7), '"') - 1) AS formula
FROM json_each('[' || replace(json_quote(coalesce(text_of('Brewfile'), '')), '\n', '","') || ']') AS line WHERE line.value LIKE 'brew "%"%';

-- What the projects say that they use
CREATE VIEW used AS
SELECT doc.name AS project, list.key AS kind, one.value AS name
FROM doc, json_each('{"library": "libraries", "language": "languages", "platform": "platforms", "tool": "tools"}') AS list, json_each(doc.json, '$.' || list.value) AS one
WHERE doc.kind = 'project';

CREATE VIEW configuration AS
SELECT doc.name AS project, kind.key AS kind, file.value AS path
FROM doc, json_each(doc.json, '$.configuration') AS kind, json_each(kind.value) AS file WHERE doc.kind = 'project';

CREATE VIEW game AS
SELECT one.key AS name, doc.name AS project, json_extract(one.value, '$.says') AS says, json_extract(one.value, '$.make') AS make,
    json_extract(one.value, '$.xcode') AS xcode, json_extract(one.value, '$.web') AS web, json_extract(one.value, '$.header') AS header, one.value AS json
FROM doc, json_each(doc.json, '$.game') AS one WHERE doc.kind = 'project';

CREATE VIEW held AS
SELECT game.name AS host, one.value AS guest, game.project FROM game, json_each(game.json, '$.holds') AS one;

CREATE VIEW source AS
SELECT doc.name AS project, one.key AS id, json_extract(one.value, '$.kind') AS kind, json_extract(one.value, '$.medium') AS medium,
    json_extract(one.value, '$.title') AS title, json_extract(one.value, '$.author') AS author, json_extract(one.value, '$.year') AS year,
    json_extract(one.value, '$.published') AS published, json_extract(one.value, '$.url') AS url, json_extract(one.value, '$.archive') AS archive,
    json_extract(one.value, '$.basis') AS basis, json_extract(one.value, '$.licence') AS licence, json_extract(one.value, '$.because') AS because,
    coalesce(json_extract(one.value, '$.paths'), '[]') AS paths, json_extract(one.value, '$.says') AS says, one.value AS json
FROM doc, json_each(doc.json, '$.resource') AS one WHERE doc.kind = 'project';

-- The files that a log keeps of its sources. A path is in the repository, and a name without a folder only in the log.
CREATE VIEW kept AS
SELECT source.project, source.id AS resource, one.value AS path, instr(one.value, '/') > 0 AS here,
    source.project || '/' || source.id || '/' || substr(one.value, length(rtrim(one.value, replace(one.value, '/', ''))) + 1) AS name
FROM source, json_each(source.json, '$.files') AS one;

-- Whose a file is: the project's that names the longest part of its path
CREATE VIEW owned AS
SELECT listed.path, (SELECT doc.name FROM doc, json_each(doc.json, '$.owns') AS one
    WHERE doc.kind = 'project' AND (one.value = listed.path OR substr(listed.path, 1, length(one.value) + 1) = one.value || '/')
    ORDER BY length(one.value) DESC LIMIT 1) AS project
FROM listed;

-- What somebody reads: pages, plans, records. Not what has come from elsewhere with a source, or for a tool in a folder of its own such as .github.
CREATE VIEW document AS
SELECT owned.path, owned.project FROM owned
WHERE lower(owned.path) REGEXP '\.(md|markdown|rst|adoc|org|rtf|docx?|csv|tsv|xlsx?)$' AND owned.path NOT LIKE 'Vendor/%' AND owned.path NOT LIKE '.%'
    AND NOT EXISTS (SELECT 1 FROM kept WHERE kept.path = owned.path)
    AND NOT EXISTS (SELECT 1 FROM source, json_each(source.paths) AS one WHERE one.value = owned.path OR substr(owned.path, 1, length(one.value) + 1) = one.value || '/');

-- The same for what has changed in a branch. The logs, the toml files and POTSLOP/TODO.md are where a review is recorded, so they don't need one.
CREATE VIEW changed_by AS
SELECT changed.path, (SELECT doc.name FROM doc, json_each(doc.json, '$.owns') AS one
    WHERE doc.kind = 'project' AND (one.value = changed.path OR substr(changed.path, 1, length(one.value) + 1) = one.value || '/')
    ORDER BY length(one.value) DESC LIMIT 1) AS project,
    changed.path LIKE '%/potslop.sqlite' OR changed.path LIKE '%/project.toml' OR changed.path = 'POTSLOP/TODO.md' AS is_record
FROM changed;

-- What the files of the local libraries were when they came in
CREATE VIEW recorded AS
SELECT component.name AS library, 'Vendor/' || component.name || '/' || substr(line.value, 67) AS path, substr(line.value, 1, 64) AS digest,
    EXISTS (SELECT 1 FROM json_each(component.json, '$.changed') AS one WHERE one.value = substr(line.value, 67)) AS changed
FROM component, json_each('["' || replace(rtrim(text_of('Vendor/' || component.name || '/UPSTREAM.sha256'), char(10)), char(10), '","') || '"]') AS line
WHERE component.kind = 'library' AND component.origin = 'local';

-- From which year on a work is in the public domain in the United States, by its age alone: 95 years after it was published, or 100 and 110
-- for the older recordings. Of music it is the year in which it was written that counts here.
CREATE VIEW age AS
SELECT source.project, source.id, source.year, source.published, 1 + CASE
        WHEN source.medium IS NOT 'recording' THEN source.year + 95
        WHEN source.year < 1923 THEN 2021 WHEN source.year < 1947 THEN source.year + 100 WHEN source.year < 1957 THEN source.year + 110
        ELSE 2067 END AS free_from,
    1 + source.published + 95 AS free_from_publication
FROM source;

------------------------------------------------------------------------------------------- what is not as POTSLOP/SLOP.MD says

-- open: nothing is broken, but something is left to do, or to be settled by the developer.
CREATE TABLE finding (rule INTEGER NOT NULL, project TEXT, what TEXT NOT NULL, open INTEGER NOT NULL DEFAULT 0);

CREATE VIEW broken AS

-- 1: the hub lists the projects, and what they may be made with
SELECT 1 AS rule, NULL AS project, listed.path || ' is there, and hub.toml does not list the project' AS what, 0 AS open
FROM listed WHERE listed.path LIKE '%/project.toml' AND listed.path NOT LIKE '%/tests/%'
    AND NOT EXISTS (SELECT 1 FROM project WHERE project.name || '/project.toml' = listed.path)
UNION ALL
SELECT 1, used.project, 'the ' || used.kind || ' ' || used.name || ' is not in hub.toml', 0
FROM used WHERE NOT EXISTS (SELECT 1 FROM component WHERE component.kind = used.kind AND component.name = used.name)
UNION ALL
SELECT 1, NULL, 'no project uses the ' || component.kind || ' ' || component.name || ', which hub.toml lists', 0
FROM component WHERE NOT EXISTS (SELECT 1 FROM used WHERE used.kind = component.kind AND used.name = component.name)

-- 2: every project says what it has, and everything belongs to a project
UNION ALL
SELECT 2, NULL, owned.path || ' belongs to no project', 0 FROM owned WHERE owned.project IS NULL
UNION ALL
SELECT 2, configuration.project, configuration.path || ' is not there', 0 FROM configuration WHERE NOT is_there(configuration.path)
UNION ALL
SELECT 2, configuration.project, configuration.path || ' is no configuration of the kind ' || configuration.kind, 0
FROM configuration JOIN configuration_kind USING (kind) WHERE '/' || configuration.path NOT LIKE configuration_kind.pattern
UNION ALL
SELECT 2, (SELECT project FROM owned WHERE owned.path = listed.path), listed.path || ' is a configuration that no project names', 0
FROM listed JOIN configuration_kind ON '/' || replace(listed.path, '/project.xcproj', '') LIKE configuration_kind.pattern
WHERE listed.path NOT LIKE 'Vendor/%' AND listed.path NOT LIKE '%/tests/%'
    AND NOT EXISTS (SELECT 1 FROM configuration WHERE configuration.path = replace(listed.path, '/project.xcproj', ''))
UNION ALL
SELECT 2, game.project, 'the Makefile has no "make ' || game.make || '", which is to start ' || game.name, 0
FROM game WHERE NOT text_of('Makefile') REGEXP ('##   make ' || substr(game.make, 1, instr(game.make || ' ', ' ') - 1) || '( |' || char(10) || ')')
UNION ALL
SELECT 2, game.project, 'the Xcode project has no scheme ' || game.xcode, 0
FROM game WHERE game.xcode IS NOT NULL AND NOT EXISTS (SELECT 1 FROM listed WHERE listed.path LIKE '%/xcschemes/' || game.xcode || '.xcscheme')
UNION ALL
SELECT 2, game.project, 'README.MD does not list ' || game.name, 0 FROM game WHERE instr(text_of('README.MD'), '| ' || game.name || ' ') = 0

-- 3 and 4: libraries are local, complete and as they came in, or from the platform; and versions agree
UNION ALL
SELECT 3, NULL, 'hub.toml does not say whether ' || component.name || ' is local or from the platform', 0
FROM component WHERE component.kind = 'library' AND component.origin IS NULL
UNION ALL
SELECT 3, NULL, 'hub.toml does not say how macOS or Ubuntu gets ' || component.name, 0
FROM component WHERE (component.origin = 'platform' OR component.kind = 'tool') AND component.macOS IS NULL AND component.Ubuntu IS NULL
UNION ALL
SELECT 3, NULL, 'the Brewfile does not have ' || brewed.formula || ', which hub.toml names for ' || brewed.name, 0
FROM brewed WHERE is_there('Brewfile') AND NOT EXISTS (SELECT 1 FROM in_brewfile WHERE in_brewfile.formula = brewed.formula)
UNION ALL
SELECT 3, NULL, 'the Brewfile has ' || in_brewfile.formula || ', which hub.toml does not name', 0
FROM in_brewfile WHERE NOT EXISTS (SELECT 1 FROM brewed WHERE brewed.formula = in_brewfile.formula)
UNION ALL
SELECT 3, NULL, 'Vendor/' || component.name || ' has no UPSTREAM.sha256, the record of its files', 0
FROM component WHERE component.origin = 'local' AND text_of('Vendor/' || component.name || '/UPSTREAM.sha256') IS NULL
UNION ALL
SELECT 3, NULL, recorded.path || CASE
        WHEN sha256(data_of(recorded.path)) IS NULL THEN ' is missing'
        WHEN recorded.changed THEN ' is listed as changed, and is as it came in'
        ELSE ' is not as it came in, and hub.toml does not list it as changed' END, 0
FROM recorded WHERE (sha256(data_of(recorded.path)) IS recorded.digest) = recorded.changed OR sha256(data_of(recorded.path)) IS NULL
UNION ALL
SELECT 3, NULL, listed.path || CASE WHEN component.name IS NULL THEN ' is of no library in hub.toml' ELSE ' is not in the record of its library' END, 0
FROM listed LEFT JOIN component ON component.kind = 'library' AND component.origin = 'local' AND listed.path LIKE 'Vendor/' || component.name || '/%'
WHERE listed.path LIKE 'Vendor/%/%' AND listed.path NOT LIKE '%/UPSTREAM.sha256' AND is_there(listed.path)
    AND NOT EXISTS (SELECT 1 FROM recorded WHERE recorded.path = listed.path)
UNION ALL
SELECT 4, NULL, pin.key || ' does not have "' || replace(pin.value, '{version}', component.number) || '", the version of ' || component.name || ' in hub.toml', 0
FROM component, json_each(component.json, '$.pinned') AS pin
WHERE instr(coalesce(text_of(pin.key), ''), replace(pin.value, '{version}', component.number)) = 0

-- 5: a game that is held is a library with a header, and is a game by itself
UNION ALL
SELECT 5, held.project, held.host || ' holds ' || held.guest || CASE WHEN game.name IS NULL THEN ', which is no game here' ELSE ', which names no header' END, 0
FROM held LEFT JOIN game ON game.name = held.guest WHERE game.header IS NULL
UNION ALL
SELECT 5, game.project, game.header || ' is not there', 0 FROM game WHERE game.header IS NOT NULL AND NOT is_there(game.header)

-- 11: licences of libraries, and which languages
UNION ALL
SELECT 11, NULL, 'hub.toml does not list the licence ' || one.value || ' of ' || component.name, 0
FROM component, json_each('["' || replace(replace(replace(replace(component.licence, '(', ''), ')', ''), ' AND ', '","'), ' OR ', '","') || '"]') AS one
JOIN doc ON doc.kind = 'hub'
WHERE component.kind IN ('library', 'language') AND json_type(doc.json, '$.licence."' || substr(one.value || ' WITH ', 1, instr(one.value || ' WITH ', ' WITH ') - 1) || '"') IS NULL
UNION ALL
SELECT 11, NULL, 'the ' || component.kind || ' ' || component.name || ' is not allowed: ' || component.licence, 0
FROM component WHERE component.kind IN ('library', 'language') AND component.allowed = 0
UNION ALL
SELECT 11, NULL, 'the ' || component.kind || ' ' || component.name || ' is not settled: ' || component.licence, 1
FROM component WHERE component.kind IN ('library', 'language') AND component.allowed IS NULL

UNION ALL
SELECT 11, owned.project, 'has files in ' || language_of.name || ', which project.toml does not name: ' || min(owned.path), 0
FROM owned JOIN language_of ON owned.path LIKE '%.' || language_of.ending
WHERE owned.path NOT LIKE 'Vendor/%' AND NOT EXISTS (SELECT 1 FROM used WHERE used.project = owned.project AND used.kind = 'language'
    AND (used.name = language_of.name OR used.name LIKE language_of.name || ' %'))
GROUP BY owned.project, language_of.name

-- 12: platforms
UNION ALL
SELECT 12, NULL, 'the platform ' || component.name || CASE WHEN component.allowed = 0 THEN ' is not allowed' ELSE ' is not settled' END, component.allowed IS NULL
FROM component WHERE component.kind = 'platform' AND component.allowed IS NOT 1

-- 13 and 14: assets, and the year of a work
UNION ALL
SELECT 13, source.project, source.id || ' does not say why it may be used: free, agent or developer', 0
FROM source WHERE source.kind = 'asset' AND source.basis IS NULL
UNION ALL
SELECT 13, source.project, source.id || ' is free to use, and does not say under which licence', 0
FROM source WHERE source.basis = 'free' AND source.licence IS NULL
UNION ALL
SELECT 14, source.project, source.id || ' has no year', source.licence IS NOT 'public domain'
FROM source WHERE source.year IS NULL AND source.because IS NULL AND (source.medium = 'music' OR source.licence = 'public domain')
UNION ALL
SELECT 14, source.project, source.id || ' is from ' || source.year || ', and not free by its age before ' || age.free_from, 0
FROM source JOIN age USING (project, id) WHERE source.licence = 'public domain' AND source.because IS NULL AND age.free_from > (SELECT year FROM today)
UNION ALL
SELECT 14, source.project, source.id || ' was written in ' || source.year || ' and published in ' || source.published || '. US law counts from publication: it is free from '
    || age.free_from_publication || ' on', 1
FROM source JOIN age USING (project, id)
WHERE source.licence = 'public domain' AND source.because IS NULL AND age.free_from <= (SELECT year FROM today) AND age.free_from_publication > (SELECT year FROM today)

-- 15 and 16: addresses, and files
UNION ALL
SELECT 15, source.project, source.id || CASE WHEN source.url IS NULL THEN ' has no address' ELSE ' has no address that lasts' END, 1
FROM source WHERE source.basis IS NOT 'agent' AND source.kind NOT IN ('genre', 'mechanic', 'spec') AND source.archive IS NULL AND (source.url IS NOT NULL OR source.basis IS NOT 'developer')
    AND coalesce(source.url, '') NOT REGEXP '^https://(doi\.org|web\.archive\.org|perma\.cc)/'
UNION ALL
SELECT 16, kept.project, kept.path || ' is not there, for ' || kept.resource, 0 FROM kept WHERE kept.here AND NOT is_there(kept.path)
UNION ALL
SELECT 16, source.project, one.value || ' is not there, for ' || source.id, 0
FROM source, json_each(source.paths) AS one WHERE NOT is_there(one.value)
UNION ALL
SELECT 16, kept.project, count(*) || ' files of ' || kept.resource || ' have the same name, and the log keeps one: ' || min(kept.path) || ' and ' || max(kept.path), 0
FROM kept GROUP BY kept.project, kept.resource, kept.name HAVING count(*) > 1
UNION ALL
SELECT 16, owned.project, owned.path || ' is an asset of no source', 0
FROM owned WHERE owned.path NOT LIKE 'Vendor/%' AND owned.path NOT LIKE '%/tests/%'
    AND lower(owned.path) REGEXP '\.(png|jpe?g|gif|svg|mp3|wav|m4a|ogg|mid|ttf|otf|fnt|glb|gltf|obj|usdz|pdf)$'
    AND NOT EXISTS (SELECT 1 FROM kept WHERE kept.path = owned.path)
    AND NOT EXISTS (SELECT 1 FROM source, json_each(source.paths) AS one WHERE one.value = owned.path OR substr(owned.path, 1, length(one.value) + 1) = one.value || '/')

-- 17: nothing from 2005 or later about commercial video games. A genre and a mechanic are always about games. With the other kinds it is for the
-- review to see.
UNION ALL
SELECT 17, source.project, source.id || ' is about games, and ' || CASE WHEN source.year IS NULL THEN 'has no year' ELSE 'from ' || source.year END
    || '. What is not the developer''s own has to be from before 2005', 0
FROM source WHERE source.kind IN ('genre', 'mechanic') AND source.basis IS NOT 'developer' AND coalesce(source.year, 2005) >= 2005

-- 21: what somebody reads is in POTSLOP, and README.MD leads there. AGENTS.md is for a tool, which looks for it at the top.
UNION ALL
SELECT 21, document.project, document.path || ' is not in POTSLOP', 0 FROM document
WHERE document.path NOT LIKE 'POTSLOP/%' AND document.path NOT IN ('README.MD', 'AGENTS.md')
UNION ALL
SELECT 21, document.project, 'README.MD does not lead to ' || document.path, 0
FROM document WHERE document.path <> 'README.MD' AND instr(coalesce(text_of('README.MD'), ''), '](' || document.path || ')') = 0
UNION ALL
SELECT 21, owned.project, mention.path || ' names ' || mention.page || ', which is not there', 0
FROM mention JOIN owned USING (path) WHERE NOT is_there(mention.page) OR NOT EXISTS (SELECT 1 FROM listed WHERE listed.path = mention.page)

-- 22: the texts that somebody reads are in one file. texts.sql has more about that.
UNION ALL
SELECT 22, project, what, open FROM ill_worded;

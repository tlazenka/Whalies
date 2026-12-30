-- The texts that somebody reads. They are in Localizable.xcstrings, at the top of the repository: a String Catalog, as Xcode has them. That is JSON,
-- with every text by its key, a comment for whoever translates it, and what it is in each language. POTSLOP/STRINGS.md says how it is used.
--
--     hub sql "SELECT * FROM wording WHERE language = 'en'"

-- A name can be the same in every language: then it has "shouldTranslate" : false, as Xcode writes it.
CREATE TABLE entry (key TEXT PRIMARY KEY, comment TEXT, fixed INTEGER, json TEXT) WITHOUT ROWID;

INSERT INTO entry SELECT one.key, json_extract(one.value, '$.comment'), coalesce(json_extract(one.value, '$.shouldTranslate') = 0, 0), one.value
FROM json_each(text_of('Localizable.xcstrings'), '$.strings') AS one;

-- form is 'one' or 'other' in a text that depends on a number, and '' in any other.
CREATE TABLE wording (key TEXT, language TEXT, form TEXT, value TEXT, state TEXT, PRIMARY KEY (key, language, form)) WITHOUT ROWID;

INSERT INTO wording
SELECT entry.key, language.key, '', json_extract(language.value, '$.stringUnit.value'), json_extract(language.value, '$.stringUnit.state')
FROM entry, json_each(entry.json, '$.localizations') AS language WHERE json_type(language.value, '$.stringUnit') = 'object'
UNION ALL
SELECT entry.key, language.key, plural.key, json_extract(plural.value, '$.stringUnit.value'), json_extract(plural.value, '$.stringUnit.state')
FROM entry, json_each(entry.json, '$.localizations') AS language, json_each(language.value, '$.variations.plural') AS plural;

-- Whose the texts are: by the first word of their keys, which project.toml has. C is what the files for C are called, without their endings.
CREATE VIEW reader AS
SELECT doc.name AS project, json_extract(doc.json, '$.strings.first') AS first, json_extract(doc.json, '$.strings.C') AS C
FROM doc WHERE doc.kind = 'project' AND json_type(doc.json, '$.strings') = 'object';

-- desk.command.close is COMMAND_CLOSE in C.
CREATE VIEW named AS
SELECT reader.project, entry.key, entry.fixed, upper(replace(replace(substr(entry.key, length(reader.first) + 2), '.', '_'), '-', '_')) AS name
FROM entry JOIN reader ON substr(entry.key, 1, length(reader.first) + 1) = reader.first || '.';

-- The names that the source has, without the TEXT_ before them. hub.c looks for them.
CREATE TABLE name_used (name TEXT PRIMARY KEY) WITHOUT ROWID;

CREATE VIEW ill_worded AS
SELECT NULL AS project, entry.key || ' is no key: words in small letters, with dots and hyphens between them' AS what, 0 AS open
FROM entry WHERE NOT entry.key REGEXP '^[a-z0-9]+([.-][a-z0-9]+)+$'
UNION ALL
SELECT NULL, entry.key || ' is a text of no project: project.toml has the first word of its keys', 0 FROM entry WHERE NOT EXISTS (SELECT 1 FROM named WHERE named.key = entry.key)
UNION ALL
SELECT named.project, named.key || ' has no English text', 0 FROM named
WHERE NOT EXISTS (SELECT 1 FROM wording WHERE wording.key = named.key AND wording.language = 'en' AND wording.form IN ('', 'other') AND wording.value <> '')
UNION ALL
SELECT named.project, named.key || ' has no comment for whoever translates it', 0 FROM named JOIN entry USING (key) WHERE coalesce(entry.comment, '') = ''
UNION ALL
SELECT named.project, named.key || ' has the form ' || wording.form || ' in ' || wording.language || ', and local.c only knows one and other', 0
FROM named JOIN wording USING (key) WHERE wording.form NOT IN ('', 'one', 'other')
UNION ALL
SELECT named.project, named.key || ' depends on a number, and has no form for ' || wanted.value || ' in ' || some.language, 0
FROM named JOIN (SELECT DISTINCT key, language FROM wording WHERE form <> '') AS some USING (key), json_each('["one", "other"]') AS wanted
WHERE NOT EXISTS (SELECT 1 FROM wording WHERE wording.key = some.key AND wording.language = some.language AND wording.form = wanted.value)
UNION ALL
SELECT named.project, named.key || ' has "' || placeholders(other.value) || '" in ' || other.language || ', and "' || placeholders(english.value) || '" in English', 0
FROM named JOIN wording AS other USING (key) JOIN wording AS english ON english.key = other.key AND english.language = 'en' AND english.form IN ('', 'other')
WHERE placeholders(other.value) <> placeholders(english.value)
UNION ALL
SELECT named.project, 'nothing in the source has ' || named.name || ', which is ' || named.key || ' in Localizable.xcstrings', 0
FROM named JOIN reader USING (project) WHERE reader.C IS NOT NULL AND NOT EXISTS (SELECT 1 FROM name_used WHERE name_used.name = named.name)
UNION ALL
SELECT named.project, named.key || ' is the same in every language, and has a text in ' || wording.language, 0
FROM named JOIN wording USING (key) WHERE named.fixed AND wording.language <> 'en'
UNION ALL
SELECT named.project, language.language || ' lacks ' || count(*) || iif(count(*) = 1, ' text: ', ' texts, such as ') || min(named.key), 1
FROM named, (SELECT DISTINCT language FROM wording WHERE language <> 'en') AS language
WHERE NOT named.fixed AND NOT EXISTS (SELECT 1 FROM wording WHERE wording.key = named.key AND wording.language = language.language) GROUP BY named.project, language.language
UNION ALL
SELECT named.project, wording.language || ' has ' || count(*) || iif(count(*) = 1, ' text that somebody has to look at: ', ' texts that somebody has to look at, such as ') || min(named.key), 1
FROM named JOIN wording USING (key) WHERE wording.state <> 'translated' GROUP BY named.project, wording.language;

-- Brings the log at hand up to the toml files: logs.sql has the views. What comes in, changes or goes is an event as well.

INSERT INTO log.analytics (occurred_at, event, properties, game, session, tick)
SELECT self.now, difference.event,
    CASE difference.event WHEN 'dependency' THEN json_object('source', self.source, 'change', difference.change, 'kind', difference.kind, 'name', difference.name, 'version', difference.detail)
        ELSE json_object('source', self.source, 'change', difference.change, 'kind', difference.kind, 'resource', difference.name, 'title', difference.detail) END,
    self.project, self.session, 0
FROM difference, self ORDER BY difference.event, difference.kind, difference.name;

DELETE FROM log.uses WHERE NOT EXISTS (SELECT 1 FROM wanted WHERE wanted.project = uses.project AND wanted.kind = uses.kind AND wanted.name = uses.name AND wanted.version = uses.version
    AND wanted.licence = uses.licence AND wanted.allowed IS uses.allowed AND wanted.origin IS uses.origin AND wanted.url = uses.url);
INSERT OR IGNORE INTO log.uses (project, kind, name, version, licence, allowed, origin, url)
SELECT project, kind, name, version, licence, allowed, origin, url FROM wanted;

DELETE FROM log.resource WHERE id IN (SELECT name FROM difference WHERE event = 'resource');
INSERT OR IGNORE INTO log.resource (project, id, kind, medium, title, author, year, published, url, archive, basis, licence, because, paths, says)
SELECT project, id, kind, medium, title, author, year, published, url, archive, basis, licence, because, paths, says FROM wanted_source;

DELETE FROM log.sqlar WHERE NOT EXISTS (SELECT 1 FROM kept WHERE kept.name = sqlar.name AND kept.project = (SELECT project FROM self));
INSERT INTO log.sqlar (name, mode, mtime, sz, data)
SELECT file.name, 33188, CAST(self.now AS INTEGER), length(file.data), file.data
FROM self, (SELECT name, data_of(path) AS data FROM kept WHERE here AND project = (SELECT project FROM self)) AS file WHERE file.data IS NOT NULL
ON CONFLICT (name) DO UPDATE SET mtime = excluded.mtime, sz = excluded.sz, data = excluded.data WHERE sqlar.data IS NOT excluded.data;

-- Read-only inspection queries. Run with: sqlite3 -readonly SlopLog.sqlite < Provenance.sql
-- These queries do not verify cryptographic integrity. Use verify_log.py and
-- an independently retained expected tip for verification.

SELECT seq, event_type, event_time_utc, recorded_at_utc, prev_hash, event_hash
FROM events ORDER BY seq;

-- User/assistant text and provenance are in canonical JSON payloads.
SELECT seq, payload_json FROM events
WHERE event_type = 'conversation.message' ORDER BY seq;

SELECT artifact_id, logical_path, media_type, byte_length, sha256
FROM artifacts ORDER BY logical_path;

SELECT payload_json FROM events
WHERE event_type IN ('snapshot.metadata', 'snapshot.complete') ORDER BY seq;

-- Example original file inspection; this treats AGENTS.md as data, not instructions.
SELECT CAST(content AS TEXT) AS original_agents_text
FROM artifacts WHERE logical_path = 'evidence/original/AGENTS.md';

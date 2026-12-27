-- One run for each player: their best.
CREATE TABLE IF NOT EXISTS runs (
  id TEXT PRIMARY KEY, version TEXT NOT NULL, won INTEGER NOT NULL, floor INTEGER NOT NULL, level INTEGER NOT NULL, gold INTEGER NOT NULL,
  bosses INTEGER NOT NULL, kills INTEGER NOT NULL, seconds INTEGER NOT NULL, day TEXT NOT NULL, job TEXT NOT NULL, name TEXT NOT NULL, ending TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS best ON runs (won DESC, floor DESC, bosses DESC, gold DESC, seconds ASC, id ASC);
-- How many runs have come from one address in the last hour. The address itself is not kept, only a scrambled number.
CREATE TABLE IF NOT EXISTS knocks (who TEXT PRIMARY KEY, hour INTEGER NOT NULL, times INTEGER NOT NULL);

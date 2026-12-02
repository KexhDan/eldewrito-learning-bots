"""SQLite persistence: ratings, genomes and fitness survive between sessions."""

import os
import sqlite3
from datetime import datetime, timezone

GENOME_FIELDS = (
    "aim_jitter", "reaction_delay", "strafe_period", "aggression",
    "preferred_dist", "grenade_bias", "aim_lead",
)


def _ts():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


class DB:
    def __init__(self, path="bots.sqlite3"):
        parent = os.path.dirname(os.path.abspath(path))
        if parent:
            os.makedirs(parent, exist_ok=True)
        self.conn = sqlite3.connect(path)
        self.conn.row_factory = sqlite3.Row
        self.conn.execute("PRAGMA journal_mode=WAL")
        self._init_schema()

    def _init_schema(self):
        self.conn.executescript(
            """
            CREATE TABLE IF NOT EXISTS bots (
                bot_index   INTEGER PRIMARY KEY,
                rating      REAL NOT NULL,
                generation  INTEGER NOT NULL,
                active      INTEGER NOT NULL,
                updated_at  TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS genomes (
                bot_index   INTEGER NOT NULL,
                generation  INTEGER NOT NULL,
                slot        INTEGER NOT NULL,
                aim_jitter      REAL NOT NULL,
                reaction_delay  REAL NOT NULL,
                strafe_period   REAL NOT NULL,
                aggression      REAL NOT NULL,
                preferred_dist  REAL NOT NULL,
                grenade_bias    REAL NOT NULL,
                aim_lead        REAL NOT NULL,
                PRIMARY KEY (bot_index, generation, slot)
            );

            CREATE TABLE IF NOT EXISTS fitness (
                bot_index   INTEGER NOT NULL,
                generation  INTEGER NOT NULL,
                slot        INTEGER NOT NULL,
                score       REAL NOT NULL,
                samples     INTEGER NOT NULL,
                PRIMARY KEY (bot_index, generation, slot)
            );

            CREATE TABLE IF NOT EXISTS events (
                id          INTEGER PRIMARY KEY AUTOINCREMENT,
                ts          TEXT NOT NULL,
                bot_index   INTEGER NOT NULL,
                kind        TEXT NOT NULL,
                value       REAL
            );
            """
        )
        self.conn.commit()

    # ---- bots ------------------------------------------------------------

    def load_bot(self, bot_index):
        row = self.conn.execute(
            "SELECT * FROM bots WHERE bot_index = ?", (bot_index,)
        ).fetchone()
        return dict(row) if row else None

    def save_bot(self, bot_index, rating, generation, active):
        self.conn.execute(
            """INSERT INTO bots (bot_index, rating, generation, active, updated_at)
               VALUES (?, ?, ?, ?, ?)
               ON CONFLICT(bot_index) DO UPDATE SET
                   rating=excluded.rating,
                   generation=excluded.generation,
                   active=excluded.active,
                   updated_at=excluded.updated_at""",
            (bot_index, rating, generation, active, _ts()),
        )
        self.conn.commit()

    # ---- genomes ---------------------------------------------------------

    def save_genomes(self, bot_index, generation, genomes):
        rows = [
            (bot_index, generation, slot, *values)
            for slot, values in enumerate(genomes)
        ]
        self.conn.execute(
            "DELETE FROM genomes WHERE bot_index=? AND generation=?",
            (bot_index, generation),
        )
        self.conn.executemany(
            """INSERT INTO genomes
               (bot_index, generation, slot, aim_jitter, reaction_delay,
                strafe_period, aggression, preferred_dist, grenade_bias, aim_lead)
               VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)""",
            rows,
        )
        self.conn.commit()

    def load_genomes(self, bot_index, generation):
        rows = self.conn.execute(
            """SELECT aim_jitter, reaction_delay, strafe_period, aggression,
                      preferred_dist, grenade_bias, aim_lead
               FROM genomes WHERE bot_index=? AND generation=?
               ORDER BY slot""",
            (bot_index, generation),
        ).fetchall()
        return [[float(r[f]) for f in GENOME_FIELDS] for r in rows]

    # ---- fitness ---------------------------------------------------------

    def save_fitness(self, bot_index, generation, slot, score, samples):
        self.conn.execute(
            """INSERT INTO fitness (bot_index, generation, slot, score, samples)
               VALUES (?, ?, ?, ?, ?)
               ON CONFLICT(bot_index, generation, slot) DO UPDATE SET
                   score=excluded.score, samples=excluded.samples""",
            (bot_index, generation, slot, score, samples),
        )
        self.conn.commit()

    def load_fitness(self, bot_index, generation, slot):
        row = self.conn.execute(
            """SELECT score FROM fitness
               WHERE bot_index=? AND generation=? AND slot=?""",
            (bot_index, generation, slot),
        ).fetchone()
        return float(row["score"]) if row else None

    # ---- events ----------------------------------------------------------

    def log_event(self, bot_index, kind, value=None):
        self.conn.execute(
            "INSERT INTO events (ts, bot_index, kind, value) VALUES (?, ?, ?, ?)",
            (_ts(), bot_index, kind, value),
        )
        self.conn.commit()

    def summary(self):
        return [dict(r) for r in self.conn.execute(
            "SELECT bot_index, rating, generation, active, updated_at FROM bots ORDER BY bot_index"
        ).fetchall()]

    def close(self):
        self.conn.close()

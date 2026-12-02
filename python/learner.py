"""Adaptive bot brain: Elo-style rating + evolutionary parameter search.

Each bot owns a population of genomes (7 normalised parameters). Every
`window` observations the current genome is scored, the elite survive, and
new genomes are created by crossover + gaussian mutation. Everything is
persisted in SQLite so the learning continues across sessions.
"""

import random
from dataclasses import dataclass

from db import DB, GENOME_FIELDS


def clamp(v, lo=0.0, hi=1.0):
    return max(lo, min(hi, v))


def random_genome():
    # Aim jitter starts fairly high: the bot gets more precise as it learns.
    return [
        random.uniform(0.45, 0.85),  # aim_jitter
        random.uniform(0.35, 0.75),  # reaction_delay
        random.uniform(0.20, 0.70),  # strafe_period
        random.uniform(0.30, 0.70),  # aggression
        random.uniform(0.20, 0.60),  # preferred_dist
        random.uniform(0.10, 0.50),  # grenade_bias
        random.uniform(0.20, 0.60),  # aim_lead
    ]


@dataclass
class Genome:
    values_list: tuple

    @classmethod
    def from_values(cls, values):
        return cls(tuple(float(v) for v in values[:7]))

    def values(self):
        return list(self.values_list)


class BotBrain:
    def __init__(self, idx, db: DB, window=200, population=8,
                 mutation=0.12, elite=2):
        self.idx = idx
        self.db = db
        self.window = window
        self.population = population
        self.mutation = mutation
        self.elite = elite

        saved = db.load_bot(idx)
        if saved:
            self.rating = float(saved["rating"])
            self.generation = int(saved["generation"])
            self.active = int(saved["active"])
            genes = db.load_genomes(idx, self.generation)
            self.genomes = [Genome.from_values(v) for v in genes]
            while len(self.genomes) < population:
                self.genomes.append(Genome.from_values(random_genome()))
            self.genomes = self.genomes[:population]
        else:
            self.rating = 1000.0
            self.generation = 0
            self.active = 0
            self.genomes = [Genome.from_values(random_genome())
                            for _ in range(population)]
            self._persist()

        self.reward = 0.0
        self.observations = 0
        self.prev = None

    # ---- observation -----------------------------------------------------

    def observe(self, st):
        if self.prev is not None:
            kills = st.kills - self.prev.kills
            deaths = st.deaths - self.prev.deaths

            if kills > 0:
                self.reward += 10.0 * kills
                self.rating += 24.0 * kills
                self.db.log_event(self.idx, "kill", float(kills))
            if deaths > 0:
                self.reward -= 7.0 * deaths
                self.rating -= 20.0 * deaths
                self.db.log_event(self.idx, "death", float(deaths))

            # Penalise sloppy aim, reward staying alive near the player.
            self.reward -= min(max(st.aim_error, 0.0), 1.0) * 1.5
            if st.bot_health > self.prev.bot_health:
                self.reward += 0.5

            self.rating = clamp(self.rating, 400.0, 2400.0)

        self.prev = st
        self.observations += 1
        if self.observations >= self.window:
            self.evolve()

    # ---- evolution -------------------------------------------------------

    def evolve(self):
        active_genome = self.genomes[self.active].values()
        self.db.save_fitness(
            self.idx, self.generation, self.active,
            self.reward, self.observations,
        )

        scored = []
        for slot, genome in enumerate(self.genomes):
            score = self.db.load_fitness(self.idx, self.generation, slot)
            if score is None:
                score = self.reward if slot == self.active else -1e9
            scored.append((score, genome.values()))

        scored.sort(key=lambda item: item[0], reverse=True)
        elites = [values for _, values in scored[:self.elite]]

        children = [list(v) for v in elites]
        while len(children) < self.population:
            a, b = random.choice(elites), random.choice(elites)
            child = [
                a[j] if random.random() < 0.5 else b[j]
                for j in range(7)
            ]
            child = [
                clamp(v + random.gauss(0.0, self.mutation))
                for v in child
            ]
            children.append(child)

        best = scored[0][0]
        print(f"[bot {self.idx}] gen {self.generation:>3}  "
              f"rating {self.rating:>6.0f}  fitness {best:>8.1f}",
              flush=True)

        self.generation += 1
        self.active = 0
        self.genomes = [Genome.from_values(v) for v in children]
        self._persist()
        self.reward = 0.0
        self.observations = 0

    def _persist(self):
        self.db.save_bot(self.idx, self.rating, self.generation, self.active)
        self.db.save_genomes(
            self.idx, self.generation,
            [g.values() for g in self.genomes],
        )

    # ---- output ----------------------------------------------------------

    def params(self, st):
        g = self.genomes[self.active].values()
        skill = clamp((self.rating - 800.0) / 1600.0)

        # Higher skill -> tighter aim, faster reactions, more aggression.
        values = [
            clamp(g[0] * (1.0 - 0.55 * skill)),  # aim_jitter
            clamp(g[1] * (1.0 - 0.45 * skill)),  # reaction_delay
            clamp(g[2]),                          # strafe_period
            clamp(g[3] * (0.60 + 0.40 * skill)),  # aggression
            clamp(g[4]),                          # preferred_dist
            clamp(g[5] * (0.50 + 0.50 * skill)),  # grenade_bias
            clamp(g[6]),                          # aim_lead
            skill,                                # skill (0..1)
        ]
        return values + [float(self.generation)]


class Learner:
    """Lazy container: one BotBrain per bot index."""

    def __init__(self, bots=4, db_path="bots.sqlite3", window=200,
                 population=8, mutation=0.12, elite=2):
        self.db = DB(db_path)
        self.bots = bots
        self.window = window
        self.population = population
        self.mutation = mutation
        self.elite = elite
        self.brains = {}

    def brain(self, idx):
        if idx < 0 or idx >= self.bots:
            return None
        if idx not in self.brains:
            self.brains[idx] = BotBrain(
                idx, self.db,
                window=self.window,
                population=self.population,
                mutation=self.mutation,
                elite=self.elite,
            )
        return self.brains[idx]

    def observe(self, idx, st):
        brain = self.brain(idx)
        if brain:
            brain.observe(st)

    def params(self, idx, st):
        brain = self.brain(idx)
        if brain:
            return brain.params(st)
        # Unknown bot index: neutral parameters.
        return [0.5] * 8 + [0.0]

    def summary(self):
        return self.db.summary()

    def close(self):
        self.db.close()

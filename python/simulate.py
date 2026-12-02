"""Fake game client: validates the whole learning loop without ElDewrito.

Run trainer.py in one terminal, then:
    python simulate.py --ticks 1000

It generates synthetic BotState packets, receives BotParams, and prints how
the rating / generation evolve. Useful to confirm persistence before you
start filling in real memory offsets.
"""

import argparse
import math
import random
import socket
import time

from protocol import (
    BOT_PARAMS_SIZE, BotState, recv_exact,
    pack_state, unpack_params,
)


def simulate(opts):
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(2.0)
    sock.connect((opts.host, opts.port))
    print(f"[sim] conectado; {opts.ticks} ticks a {opts.hz} Hz", flush=True)

    state = BotState(bot_index=0, bot_health=100.0, player_health=100.0)
    t = 0.0
    next_kill = opts.period
    next_death = opts.period * 1.7

    try:
        for tick in range(opts.ticks):
            t += 1.0 / opts.hz
            state.pos_x = math.sin(t * 0.7) * 20.0
            state.pos_y = math.cos(t * 0.5) * 20.0
            state.pos_z = 1.0
            state.player_x = math.sin(t * 0.63 + 1.0) * 20.0
            state.player_y = math.cos(t * 0.47 + 1.0) * 20.0
            state.player_z = 1.0
            state.distance = math.hypot(
                state.pos_x - state.player_x,
                state.pos_y - state.player_y,
            )
            state.match_time = t
            state.aim_error = random.uniform(0.0, 0.35)
            state.bot_health = max(1.0, 100.0 - (tick % 150) * 0.5)

            if t >= next_kill:
                state.kills += 1
                next_kill += opts.period
            if t >= next_death:
                state.deaths += 1
                next_death += opts.period * 1.7

            sock.sendall(pack_state(state))
            data = recv_exact(sock, BOT_PARAMS_SIZE)
            if not data:
                print("[sim] servidor cerró la conexión", flush=True)
                break
            params = unpack_params(data)

            if tick % 50 == 0 or tick == opts.ticks - 1:
                print(
                    f"[sim] t={t:6.1f}s  K/D={state.kills}/{state.deaths}  "
                    f"skill={params[7]:.3f}  jitter={params[0]:.3f}  "
                    f"aggr={params[3]:.3f}  gen={int(params[8])}",
                    flush=True,
                )
            time.sleep(1.0 / opts.hz)
    finally:
        sock.close()


def main():
    p = argparse.ArgumentParser(description="Synthetic client for trainer.py")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=47777)
    p.add_argument("--ticks", type=int, default=1000)
    p.add_argument("--hz", type=float, default=10.0)
    p.add_argument("--period", type=float, default=12.0,
                   help="segundos simulados entre bajas del bot")
    simulate(p.parse_args())


if __name__ == "__main__":
    main()

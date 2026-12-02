"""Trainer server: talks to the injected DLL over TCP loopback.

Usage:
    python trainer.py --bots 4

The DLL connects to 127.0.0.1:47777, sends one BotState per bot per tick,
and receives one BotParams back. No third-party packages required.
"""

import argparse
import socket
import time

from learner import Learner
from protocol import BOT_STATE_SIZE, recv_exact, unpack_state, pack_params


def serve(opts):
    learner = Learner(
        bots=opts.bots,
        db_path=opts.db,
        window=opts.window,
        population=opts.population,
        mutation=opts.mutation,
        elite=opts.elite,
    )

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind((opts.host, opts.port))
    server.listen(1)
    print(f"[trainer] escuchando en {opts.host}:{opts.port} "
          f"({opts.bots} bots, DB={opts.db})", flush=True)
    print("[trainer] pulsa Ctrl+C para cerrar", flush=True)

    try:
        while True:
            conn, addr = server.accept()
            print(f"[trainer] cliente conectado: {addr}", flush=True)
            try:
                while True:
                    data = recv_exact(conn, BOT_STATE_SIZE)
                    if not data:
                        break
                    st = unpack_state(data)
                    learner.observe(st.bot_index, st)
                    params = learner.params(st.bot_index, st)
                    conn.sendall(pack_params(params))
            except (ConnectionResetError, ConnectionAbortedError):
                pass
            except OSError as exc:
                print(f"[trainer] error de socket: {exc}", flush=True)
            finally:
                conn.close()
                print("[trainer] cliente desconectado", flush=True)
    except KeyboardInterrupt:
        print("\n[trainer] guardando y cerrando...", flush=True)
        for row in learner.summary():
            print(f"  bot {row['bot_index']}: rating={row['rating']:.0f} "
                  f"gen={row['generation']}", flush=True)
    finally:
        learner.close()
        server.close()


def main():
    p = argparse.ArgumentParser(description="Adaptive bots trainer for ElDewrito")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=47777)
    p.add_argument("--bots", type=int, default=4)
    p.add_argument("--db", default="bots.sqlite3")
    p.add_argument("--window", type=int, default=200,
                   help="observaciones por generación (200 @ 10Hz = 20s)")
    p.add_argument("--population", type=int, default=8)
    p.add_argument("--mutation", type=float, default=0.12)
    p.add_argument("--elite", type=int, default=2)
    serve(p.parse_args())


if __name__ == "__main__":
    main()

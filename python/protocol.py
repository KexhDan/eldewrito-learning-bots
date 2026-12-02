"""Binary protocol shared with the injected DLL.

Little-endian packed structs. Keep in sync with dll/src/protocol.h.

BotState (64 bytes):
    i   bot_index
    6f  pos_x, pos_y, pos_z, player_x, player_y, player_z
    2f  bot_health, player_health
    2i  bot_weapon, player_weapon
    2f  distance, match_time
    2i  kills, deaths
    f   aim_error

BotParams (36 bytes):
    8f  aimJitter, reactionDelay, strafePeriod, aggression,
        preferredDist, grenadeBias, aimLead, skill
    i   generation
"""

import struct
from dataclasses import dataclass

BOT_STATE_FMT = "<i6f2f2i2f2if"
BOT_PARAMS_FMT = "<8fi"

BOT_STATE_SIZE = struct.calcsize(BOT_STATE_FMT)
BOT_PARAMS_SIZE = struct.calcsize(BOT_PARAMS_FMT)


@dataclass
class BotState:
    bot_index: int = 0
    pos_x: float = 0.0
    pos_y: float = 0.0
    pos_z: float = 0.0
    player_x: float = 0.0
    player_y: float = 0.0
    player_z: float = 0.0
    bot_health: float = 100.0
    player_health: float = 100.0
    bot_weapon: int = 0
    player_weapon: int = 0
    distance: float = 0.0
    match_time: float = 0.0
    kills: int = 0
    deaths: int = 0
    aim_error: float = 0.0


def pack_state(st: BotState) -> bytes:
    return struct.pack(
        BOT_STATE_FMT,
        st.bot_index,
        st.pos_x, st.pos_y, st.pos_z,
        st.player_x, st.player_y, st.player_z,
        st.bot_health, st.player_health,
        st.bot_weapon, st.player_weapon,
        st.distance, st.match_time,
        st.kills, st.deaths,
        st.aim_error,
    )


def unpack_state(data: bytes) -> BotState:
    f = struct.unpack(BOT_STATE_FMT, data)
    return BotState(
        bot_index=f[0],
        pos_x=f[1], pos_y=f[2], pos_z=f[3],
        player_x=f[4], player_y=f[5], player_z=f[6],
        bot_health=f[7], player_health=f[8],
        bot_weapon=f[9], player_weapon=f[10],
        distance=f[11], match_time=f[12],
        kills=f[13], deaths=f[14],
        aim_error=f[15],
    )


def pack_params(values) -> bytes:
    """values: 8 floats + generation int."""
    v = list(values)
    v[8] = int(v[8])
    return struct.pack(BOT_PARAMS_FMT, *v)


def unpack_params(data: bytes):
    return struct.unpack(BOT_PARAMS_FMT, data)


def recv_exact(sock, size: int):
    """Receive exactly `size` bytes, or return b'' on disconnect."""
    chunks = []
    remaining = size
    while remaining > 0:
        part = sock.recv(remaining)
        if not part:
            return b""
        chunks.append(part)
        remaining -= len(part)
    return b"".join(chunks)

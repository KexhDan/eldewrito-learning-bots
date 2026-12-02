#pragma once
#include <cstdint>

// Keep in sync with python/protocol.py
#pragma pack(push, 1)

struct BotState {
    int32_t botIndex;
    float   posX, posY, posZ;
    float   playerX, playerY, playerZ;
    float   botHealth, playerHealth;
    int32_t botWeapon, playerWeapon;
    float   distance, matchTime;
    int32_t kills, deaths;
    float   aimError;
};

struct BotParams {
    float   aimJitter;
    float   reactionDelay;
    float   strafePeriod;
    float   aggression;
    float   preferredDist;
    float   grenadeBias;
    float   aimLead;
    float   skill;
    int32_t generation;
};

#pragma pack(pop)

static_assert(sizeof(BotState) == 64, "BotState must be 64 bytes");
static_assert(sizeof(BotParams) == 36, "BotParams must be 36 bytes");

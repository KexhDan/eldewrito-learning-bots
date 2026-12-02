#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

struct Config {
    std::string module   = "eldorado.exe";
    bool        relative = true;   // addresses are offsets from module base
    int         bots     = 4;
    int         tickHz   = 10;
    std::string host     = "127.0.0.1";
    uint16_t    port     = 47777;

    // State reads. 0 means "not available" -> a neutral default is used.
    uintptr_t stateBase = 0;
    uintptr_t botStride = 0;
    uintptr_t stPosX = 0, stPosY = 0, stPosZ = 0;
    uintptr_t stPlayerX = 0, stPlayerY = 0, stPlayerZ = 0;
    uintptr_t stBotHealth = 0, stPlayerHealth = 0;
    uintptr_t stBotWeapon = 0, stPlayerWeapon = 0;
    uintptr_t stDistance = 0, stMatchTime = 0;
    uintptr_t stKills = 0, stDeaths = 0, stAimError = 0;

    // Parameter writes. 0 means "skip this write".
    uintptr_t paramsBase = 0;
    uintptr_t pAimJitter = 0, pReactionDelay = 0, pStrafePeriod = 0;
    uintptr_t pAggression = 0, pPreferredDist = 0, pGrenadeBias = 0;
    uintptr_t pAimLead = 0, pSkill = 0;

    // Optional bot spawn hook. OFF by default.
    // Requires a known function address/signature for your exact ElDewrito build.
    bool      spawnEnabled = false;
    uintptr_t spawnFunc = 0;      // RVA or absolute, per [options].relative
    int       spawnArg = 0;       // passed as first int arg when spawnArgType=int
    std::string spawnArgType = "none"; // none | int
    int       spawnCount = 1;     // how many bots per trigger
    int       spawnHotkey = 0x75; // VK_F6
    int       spawnDelayMs = 250; // delay between multiple spawns
};

Config loadConfig(const std::string& path);

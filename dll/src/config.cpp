#include "config.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) return "";
    auto last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

uintptr_t toAddr(const std::string& s) {
    if (s.empty()) return 0;
    try {
        return static_cast<uintptr_t>(std::stoull(s, nullptr, 0));
    } catch (...) {
        return 0;
    }
}

int toInt(const std::string& s, int fallback) {
    if (s.empty()) return fallback;
    try {
        return std::stoi(s, nullptr, 0);
    } catch (...) {
        return fallback;
    }
}

} // namespace

Config loadConfig(const std::string& path) {
    std::unordered_map<std::string, std::string> kv;
    std::ifstream file(path);
    std::string line;

    while (std::getline(file, line)) {
        // Strip comments and section headers.
        auto comment = line.find_first_of(";#");
        if (comment != std::string::npos) line = line.substr(0, comment);
        line = trim(line);
        if (line.empty() || line.front() == '[') continue;

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }

    auto get = [&kv](const std::string& key, const std::string& fallback = "") {
        auto it = kv.find(key);
        return it == kv.end() ? fallback : it->second;
    };
    auto addr = [&get](const std::string& key) { return toAddr(get(key)); };
    auto num = [&get](const std::string& key, int fallback) {
        return toInt(get(key), fallback);
    };

    Config c;
    c.module   = get("module", c.module);
    c.relative = toInt(get("relative", "1"), 1) != 0;
    c.bots     = std::max(1, num("bots", c.bots));
    c.tickHz   = std::max(1, std::min(60, num("tickHz", c.tickHz)));
    c.host     = get("host", c.host);
    c.port     = static_cast<uint16_t>(num("port", c.port));

    c.stateBase = addr("state.base");
    c.botStride = addr("state.stride");
    c.stPosX        = addr("state.posX");
    c.stPosY        = addr("state.posY");
    c.stPosZ        = addr("state.posZ");
    c.stPlayerX     = addr("state.playerX");
    c.stPlayerY     = addr("state.playerY");
    c.stPlayerZ     = addr("state.playerZ");
    c.stBotHealth   = addr("state.botHealth");
    c.stPlayerHealth= addr("state.playerHealth");
    c.stBotWeapon   = addr("state.botWeapon");
    c.stPlayerWeapon= addr("state.playerWeapon");
    c.stDistance    = addr("state.distance");
    c.stMatchTime   = addr("state.matchTime");
    c.stKills       = addr("state.kills");
    c.stDeaths      = addr("state.deaths");
    c.stAimError    = addr("state.aimError");

    c.paramsBase   = addr("params.base");
    c.pAimJitter   = addr("params.aimJitter");
    c.pReactionDelay = addr("params.reactionDelay");
    c.pStrafePeriod  = addr("params.strafePeriod");
    c.pAggression    = addr("params.aggression");
    c.pPreferredDist = addr("params.preferredDist");
    c.pGrenadeBias   = addr("params.grenadeBias");
    c.pAimLead       = addr("params.aimLead");
    c.pSkill         = addr("params.skill");

    c.spawnEnabled = toInt(get("spawn.enabled", "0"), 0) != 0;
    c.spawnFunc    = addr("spawn.func");
    c.spawnArg     = toInt(get("spawn.arg", "0"), 0);
    c.spawnArgType = get("spawn.argType", c.spawnArgType);
    c.spawnCount   = std::max(1, num("spawn.count", c.spawnCount));
    c.spawnHotkey  = num("spawn.hotkey", c.spawnHotkey);
    c.spawnDelayMs = std::max(0, num("spawn.delayMs", c.spawnDelayMs));

    return c;
}

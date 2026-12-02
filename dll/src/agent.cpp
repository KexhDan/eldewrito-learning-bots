#include "agent.h"

#include "config.h"
#include "ipc.h"
#include "memory.h"
#include "protocol.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> g_running{true};
std::atomic<bool> g_started{false};

std::string narrowPath(const wchar_t* wide) {
    int size = ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return "";
    std::string result(static_cast<size_t>(size), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, &result[0], size, nullptr, nullptr);
    result.resize(static_cast<size_t>(size - 1));
    return result;
}

std::string directoryOf(const std::string& file) {
    auto slash = file.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : file.substr(0, slash);
}

template <typename T>
T readOr(const Memory& mem, uintptr_t address, T fallback) {
    T value{};
    if (address != 0 && mem.readValue(address, value)) return value;
    return fallback;
}

BotParams neutralParams() {
    BotParams p{};
    p.aimJitter = 0.5f;
    p.reactionDelay = 0.5f;
    p.strafePeriod = 0.5f;
    p.aggression = 0.5f;
    p.preferredDist = 0.5f;
    p.grenadeBias = 0.5f;
    p.aimLead = 0.5f;
    p.skill = 0.0f;
    p.generation = 0;
    return p;
}

void applyParams(const Memory& mem, const Config& cfg, uintptr_t base,
                 const BotParams& p) {
    auto w = [&](uintptr_t offset, float value) {
        if (offset != 0) mem.writeValue(base + offset, value);
    };
    w(cfg.pAimJitter,     p.aimJitter);
    w(cfg.pReactionDelay, p.reactionDelay);
    w(cfg.pStrafePeriod,  p.strafePeriod);
    w(cfg.pAggression,    p.aggression);
    w(cfg.pPreferredDist, p.preferredDist);
    w(cfg.pGrenadeBias,   p.grenadeBias);
    w(cfg.pAimLead,       p.aimLead);
    w(cfg.pSkill,         p.skill);
}

void worker() {
    HMODULE self = nullptr;
    ::GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&worker), &self);

    wchar_t modulePath[MAX_PATH]{};
    ::GetModuleFileNameW(self, modulePath, MAX_PATH);
    std::string configPath = directoryOf(narrowPath(modulePath)) + "\\offsets.ini";

    Config cfg = loadConfig(configPath);
    uintptr_t base = cfg.relative ? reinterpret_cast<uintptr_t>(
        ::GetModuleHandleA(cfg.module.c_str())) : 0;
    Memory mem(base);
    IPCClient ipc(cfg.host, cfg.port);

    std::vector<BotParams> last(static_cast<size_t>(cfg.bots), neutralParams());
    const DWORD delay = 1000 / cfg.tickHz;

    using SpawnFn0 = void(__cdecl*)();
    using SpawnFn1 = void(__cdecl*)(int);
    uintptr_t spawnAddr = 0;
    if (cfg.spawnEnabled && cfg.spawnFunc != 0) {
        uintptr_t spawnBase = cfg.relative
            ? reinterpret_cast<uintptr_t>(::GetModuleHandleA(cfg.module.c_str()))
            : 0;
        spawnAddr = spawnBase + cfg.spawnFunc;
    }
    bool spawnKeyDown = false;

    while (g_running.load()) {
        // Optional: trigger bot spawn on hotkey edge. OFF by default.
        // You must provide a verified spawn.func for your exact ElDewrito build.
        if (spawnAddr != 0) {
            bool down = (::GetAsyncKeyState(cfg.spawnHotkey) & 0x8000) != 0;
            if (down && !spawnKeyDown) {
                for (int s = 0; s < cfg.spawnCount && g_running.load(); ++s) {
                    if (cfg.spawnArgType == "int") {
                        reinterpret_cast<SpawnFn1>(spawnAddr)(cfg.spawnArg);
                    } else {
                        reinterpret_cast<SpawnFn0>(spawnAddr)();
                    }
                    if (cfg.spawnDelayMs > 0) ::Sleep(static_cast<DWORD>(cfg.spawnDelayMs));
                }
            }
            spawnKeyDown = down;
        }

        for (int i = 0; i < cfg.bots; ++i) {
            uintptr_t stateAddr = cfg.stateBase + static_cast<uintptr_t>(i) * cfg.botStride;
            uintptr_t paramAddr = cfg.paramsBase + static_cast<uintptr_t>(i) * cfg.botStride;

            BotState st{};
            st.botIndex = i;
            st.posX = readOr<float>(mem, stateAddr + cfg.stPosX, 0.0f);
            st.posY = readOr<float>(mem, stateAddr + cfg.stPosY, 0.0f);
            st.posZ = readOr<float>(mem, stateAddr + cfg.stPosZ, 0.0f);
            st.playerX = readOr<float>(mem, stateAddr + cfg.stPlayerX, 0.0f);
            st.playerY = readOr<float>(mem, stateAddr + cfg.stPlayerY, 0.0f);
            st.playerZ = readOr<float>(mem, stateAddr + cfg.stPlayerZ, 0.0f);
            st.botHealth = readOr<float>(mem, stateAddr + cfg.stBotHealth, 100.0f);
            st.playerHealth = readOr<float>(mem, stateAddr + cfg.stPlayerHealth, 100.0f);
            st.botWeapon = readOr<int32_t>(mem, stateAddr + cfg.stBotWeapon, 0);
            st.playerWeapon = readOr<int32_t>(mem, stateAddr + cfg.stPlayerWeapon, 0);
            st.distance = readOr<float>(mem, stateAddr + cfg.stDistance,
                std::sqrt(std::pow(st.posX - st.playerX, 2.0f) +
                          std::pow(st.posY - st.playerY, 2.0f)));
            st.matchTime = readOr<float>(mem, stateAddr + cfg.stMatchTime, 0.0f);
            st.kills = readOr<int32_t>(mem, stateAddr + cfg.stKills, 0);
            st.deaths = readOr<int32_t>(mem, stateAddr + cfg.stDeaths, 0);
            st.aimError = readOr<float>(mem, stateAddr + cfg.stAimError, 0.25f);

            BotParams& params = last[static_cast<size_t>(i)];
            if (ipc.exchange(st, params)) {
                applyParams(mem, cfg, paramAddr, params);
            }
            // If the trainer is down, we keep the last known params.
        }
        ::Sleep(delay);
    }
}

} // namespace

extern "C" __declspec(dllexport) void StartAgent() {
    bool expected = false;
    if (!g_started.compare_exchange_strong(expected, true)) return;
    g_running.store(true);
    std::thread(worker).detach(); // detached: no static-destructor terminate at exit
}

extern "C" __declspec(dllexport) void StopAgent() {
    g_running.store(false);
}

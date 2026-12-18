#pragma once

#include <cstddef>
#include <cstdio>

namespace hibernation {

constexpr char GameData[] = "l4d2_hibernation.games";
constexpr int ReferenceBuild = 10097;

// GetMemSig may succeed with a null result or point to a different function.
// Match the Linux ABI symbol independently before calling or hooking it.
template <class Config, class Match>
void* Resolve(Config* config, Match matches, const char* key, const char* symbol,
              char* error, std::size_t maxlen)
{
    void* address = nullptr;
    const bool found = config->GetMemSig(key, &address);
    if (found && address && matches(address, symbol))
        return address;

    const char* reason = !found ? "selector missing" : !address ? "selector did not resolve"
                                                               : "unexpected engine symbol";
    std::snprintf(error, maxlen, "%s.txt Signatures \"%s\" [linux, engine]: %s (%s)",
                  GameData, key, reason, symbol);
    return nullptr;
}

// Diagnostic only. Keep any failure separate from the required binding errors.
template <class Config, class Match>
int ReadBuildNumber(Config* config, Match matches, char* warning, std::size_t maxlen)
{
    auto number = reinterpret_cast<int (*)()>(
        Resolve(config, matches, "build_number", "_Z12build_numberv", warning, maxlen));
    if (!number)
        return 0;

    const int build = number();
    if (build > 0)
        return build;

    std::snprintf(warning, maxlen, "%s.txt Signatures \"build_number\" [linux, engine]: invalid build %d",
                  GameData, build);
    return 0;
}

struct EngineBindings {
    void* server = nullptr;
    void* read = nullptr;
    void* update = nullptr;
    void* cookie = nullptr;
    void* set = nullptr;
    void* frame = nullptr;

    template <class Config, class Match>
    bool Load(Config* config, Match matches, char* error, std::size_t maxlen)
    {
        auto resolve = [&](const char* key, const char* symbol) {
            return Resolve(config, matches, key, symbol, error, maxlen);
        };
        // Stop on the first failure so SourceMod retains the original diagnostic.
        server = resolve("GameServer", "sv");
        if (!server)
            return false;
        read = resolve("CGameServer::IsHibernating", "_ZNK11CGameServer13IsHibernatingEv");
        if (!read)
            return false;
        update = resolve("CGameServer::UpdateHibernationState", "_ZN11CGameServer22UpdateHibernationStateEv");
        if (!update)
            return false;
        cookie = resolve("CBaseServer::GetReservationCookie", "_ZNK11CBaseServer20GetReservationCookieEv");
        if (!cookie)
            return false;
        set = resolve("CGameServer::SetHibernating", "_ZN11CGameServer14SetHibernatingEb");
        if (!set)
            return false;
        frame = resolve("CDedicatedServerAPI::RunFrame", "_ZN19CDedicatedServerAPI8RunFrameEv");
        return frame != nullptr;
    }
};

} // namespace hibernation

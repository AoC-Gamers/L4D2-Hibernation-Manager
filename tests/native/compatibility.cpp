#include "compatibility.h"

#include <iterator>
#include <cassert>
#include <cstring>

namespace {

int build;
int buildCalls;
int BuildNumber() { ++buildCalls; return build; }

struct Entry {
    const char* key;
    const char* symbol;
};

constexpr Entry entries[] = {
    {"build_number", "_Z12build_numberv"},
    {"GameServer", "sv"},
    {"CGameServer::IsHibernating", "_ZNK11CGameServer13IsHibernatingEv"},
    {"CGameServer::UpdateHibernationState", "_ZN11CGameServer22UpdateHibernationStateEv"},
    {"CBaseServer::GetReservationCookie", "_ZNK11CBaseServer20GetReservationCookieEv"},
    {"CGameServer::SetHibernating", "_ZN11CGameServer14SetHibernatingEb"},
    {"CDedicatedServerAPI::RunFrame", "_ZN19CDedicatedServerAPI8RunFrameEv"},
};

enum class Fault { None, Missing, Unresolved, WrongSymbol };

struct Config {
    const char* failedKey = "";
    Fault fault = Fault::None;
    int addresses[std::size(entries)]{};

    void* Address(std::size_t i)
    {
        return i == 0 ? reinterpret_cast<void*>(&BuildNumber) : &addresses[i];
    }

    bool GetMemSig(const char* key, void** address)
    {
        for (std::size_t i = 0; i < std::size(entries); ++i) {
            if (std::strcmp(entries[i].key, key) != 0)
                continue;
            if (std::strcmp(failedKey, key) == 0) {
                if (fault == Fault::Missing)
                    return false;
                if (fault == Fault::Unresolved)
                    return true;
                if (fault == Fault::WrongSymbol) {
                    *address = Address(i == 0 ? 1 : 0);
                    return true;
                }
            }
            *address = Address(i);
            return true;
        }
        return false;
    }
};

} // namespace

int main()
{
    Config config;
    auto matches = [&](void* address, const char* symbol) {
        for (std::size_t i = 0; i < std::size(entries); ++i)
            if (config.Address(i) == address)
                return std::strcmp(entries[i].symbol, symbol) == 0;
        return false;
    };
    char error[256]{};
    char warning[256]{};
    for (int version : {10096, 10097, 10098, 0, -1}) {
        build = version;
        buildCalls = 0;
        hibernation::EngineBindings b;
        assert(b.Load(&config, matches, error, sizeof(error)));
        assert(b.server == config.Address(1) && b.read == config.Address(2));
        assert(b.update == config.Address(3) && b.cookie == config.Address(4));
        assert(b.set == config.Address(5) && b.frame == config.Address(6));
        assert(buildCalls == 0 && !error[0]);
        const int reported = hibernation::ReadBuildNumber(&config, matches, warning, sizeof(warning));
        assert(buildCalls == 1 && reported == (version > 0 ? version : 0));
        if (version <= 0)
            assert(std::strstr(warning, "invalid build"));
    }

    for (const auto& entry : entries) {
        config.failedKey = entry.key;
        for (Fault fault : {Fault::Missing, Fault::Unresolved, Fault::WrongSymbol}) {
            config.fault = fault;
            error[0] = warning[0] = '\0';
            buildCalls = 0;
            hibernation::EngineBindings b;
            const char* diagnostic = error;
            if (std::strcmp(entry.key, "build_number") == 0) {
                assert(b.Load(&config, matches, error, sizeof(error)));
                assert(!error[0]);
                assert(!hibernation::ReadBuildNumber(&config, matches, warning, sizeof(warning)));
                diagnostic = warning;
            } else {
                assert(!b.Load(&config, matches, error, sizeof(error)));
            }
            assert(buildCalls == 0);
            assert(std::strstr(diagnostic, entry.key));
            assert(std::strstr(diagnostic, fault == Fault::Missing ? "selector missing" :
                                           fault == Fault::Unresolved ? "selector did not resolve" :
                                                                        "unexpected engine symbol"));
        }
    }
}

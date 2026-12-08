#include <smsdk_ext.h>
#include <eiface.h>
#include <tier1/convar.h>
#include <safetyhook.hpp>

#include <cstdio>
#include <utility>

#include "transition.h"

namespace {

constexpr char GameData[] = "l4d2_hibernation.games";
constexpr char Library[] = "l4d2_hibernation";
constexpr int SupportedBuild = 10097;

using BuildNumber = int (*)();
using ReadHibernation = bool (*)(const void*);
using SetHibernation = void (*)(void*, bool);

ConVar adminBlock("l4d2_hibernation_block", "0", FCVAR_NONE,
                  "Keep the L4D2 dedicated server awake", true, 0.0f, true, 1.0f);

ReadHibernation readHibernation = nullptr;
void* gameServer = nullptr;
safetyhook::InlineHook hibernationHook;
HibernationTransition transition;
IForward* beforeEnter = nullptr;
IForward* afterEnter = nullptr;
IForward* afterExit = nullptr;

void* ResolveEngineSymbol(IGameConfig* config, const char* key, char* error, size_t maxlen)
{
    void* address = nullptr;
    const bool found = config->GetMemSig(key, &address);
    if (!found || !address) {
        std::snprintf(error, maxlen, "%s.txt Signatures \"%s\" [linux, engine]: %s", GameData,
                      key, found ? "selector did not resolve" : "selector missing");
        return nullptr;
    }
    return address;
}

void OnSetHibernating(void* server, bool requested)
{
    const auto original = hibernationHook.original<SetHibernation>();
    if (server != gameServer) {
        original(server, requested);
        return;
    }
    transition.Run(requested, HibernationTransition::Clock::now(),
        [server] { return readHibernation(server); },
        [] { return adminBlock.GetBool(); },
        [] {
            cell_t result = Pl_Continue;
            beforeEnter->Execute(&result);
            return result < Pl_Handled;
        },
        [server, original](bool entering) { original(server, entering); },
        [](bool hibernating) { (hibernating ? afterEnter : afterExit)->Execute(); });
}

cell_t NativeIsHibernating(IPluginContext*, const cell_t*)
{
    return readHibernation(gameServer);
}

cell_t NativeIsBlocked(IPluginContext*, const cell_t*)
{
    return transition.IsBlocked(adminBlock.GetBool(), HibernationTransition::Clock::now());
}

const sp_nativeinfo_t natives[] = {
    {"L4D2_Hibernation_IsHibernating", NativeIsHibernating},
    {"L4D2_Hibernation_IsBlocked", NativeIsBlocked},
    {nullptr, nullptr},
};

class HibernationExtension final : public SDKExtension {
public:
    bool SDK_OnMetamodLoad(ISmmAPI* ismm, char* error, size_t maxlen, bool) override
    {
        GET_V_IFACE_CURRENT(GetEngineFactory, cvar_, ICvar, CVAR_INTERFACE_VERSION);
        IVEngineServer* engineServer = nullptr;
        GET_V_IFACE_CURRENT(GetEngineFactory, engineServer, IVEngineServer, INTERFACEVERSION_VENGINESERVER);
        if (!engineServer->IsDedicatedServer()) {
            std::snprintf(error, maxlen, "L4D2 Hibernation Manager requires a dedicated server");
            return false;
        }
        return true;
    }

    bool SDK_OnLoad(char* error, size_t maxlen, bool) override
    {
        if (cvar_->FindVar(adminBlock.GetName())) {
            std::snprintf(error, maxlen, "The ConVar %s is already registered", adminBlock.GetName());
            return false;
        }
        if (!LoadHook(error, maxlen)) {
            META_CONPRINTF("[L4D2-HIB] %s\n", error);
            ReleaseHook();
            return false;
        }

        g_pCVar = cvar_;
        adminBlock.SetValue(0);
        if (!META_REGCVAR(&adminBlock)) {
            META_UNREGCVAR(&adminBlock);
            ReleaseHook();
            std::snprintf(error, maxlen, "Could not register %s", adminBlock.GetName());
            return false;
        }
        sharesys->AddNatives(myself, natives);
        sharesys->RegisterLibrary(myself, Library);
        return true;
    }

    void SDK_OnUnload() override
    {
        ReleaseHook();
        META_UNREGCVAR(&adminBlock);
    }

private:
    ICvar* cvar_ = nullptr;

    bool LoadHook(char* error, size_t maxlen)
    {
        IGameConfig* config = nullptr;
        char configError[256]{};
        if (!gameconfs->LoadGameConfigFile(GameData, &config, configError, sizeof(configError))) {
            std::snprintf(error, maxlen, "Could not load %s.txt: %s", GameData, configError);
            if (config)
                gameconfs->CloseGameConfigFile(config);
            return false;
        }

        auto buildNumber = reinterpret_cast<BuildNumber>(ResolveEngineSymbol(config, "build_number", error, maxlen));
        void* target = nullptr;
        if (buildNumber) {
            const int build = buildNumber();
            if (build != SupportedBuild) {
                std::snprintf(error, maxlen, "Engine build %d is unsupported; expected %d", build, SupportedBuild);
            } else {
                gameServer = ResolveEngineSymbol(config, "GameServer", error, maxlen);
                if (gameServer)
                    readHibernation = reinterpret_cast<ReadHibernation>(
                        ResolveEngineSymbol(config, "CGameServer::IsHibernating", error, maxlen));
                if (readHibernation)
                    target = ResolveEngineSymbol(config, "CGameServer::SetHibernating", error, maxlen);
            }
        }
        gameconfs->CloseGameConfigFile(config);
        if (!target)
            return false;

        beforeEnter = forwards->CreateForward("L4D2_OnHibernationEnter_Pre", ET_Event, 0, nullptr);
        afterEnter = forwards->CreateForward("L4D2_OnHibernationEnter_Post", ET_Ignore, 0, nullptr);
        afterExit = forwards->CreateForward("L4D2_OnHibernationExit_Post", ET_Ignore, 0, nullptr);
        if (!beforeEnter || !afterEnter || !afterExit) {
            std::snprintf(error, maxlen, "Could not create the hibernation forwards");
            return false;
        }

        auto hook = safetyhook::InlineHook::create(target, reinterpret_cast<void*>(&OnSetHibernating),
                                                   safetyhook::InlineHook::StartDisabled);
        if (!hook) {
            std::snprintf(error, maxlen, "Could not prepare CGameServer::SetHibernating hook (%d)",
                          static_cast<int>(hook.error().type));
            return false;
        }
        hibernationHook = std::move(hook.value());
        if (!hibernationHook.enable()) {
            std::snprintf(error, maxlen, "Could not enable CGameServer::SetHibernating hook");
            return false;
        }
        return true;
    }

    void ReleaseHook()
    {
        hibernationHook.reset();
        for (IForward* forward : {beforeEnter, afterEnter, afterExit}) {
            if (forward)
                forwards->ReleaseForward(forward);
        }
        beforeEnter = afterEnter = afterExit = nullptr;
        gameServer = nullptr;
        readHibernation = nullptr;
        transition = {};
    }
};

HibernationExtension extension;

} // namespace

SDKExtension* g_pExtensionIface = &extension;

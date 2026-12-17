#include <smsdk_ext.h>
#include <eiface.h>
#include <tier1/convar.h>
#include <safetyhook.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <utility>

#include "transition.h"

namespace {

constexpr char GameData[] = "l4d2_hibernation.games";
constexpr char Library[] = "l4d2_hibernation";
constexpr int SupportedBuild = 10097;

using BuildNumber = int (*)();
using ReadHibernation = bool (*)(const void*);
using SetHibernation = void (*)(void*, bool);
using CheckSourceTV = bool (*)(const void*);

ConVar adminBlock("l4d2_hibernation_block", "0", FCVAR_NONE,
                  "Keep the L4D2 dedicated server awake", true, 0.0f, true, 1.0f);
ConVar preserveSourceTV("l4d2_hibernation_preserve_sourcetv", "0", FCVAR_NONE,
                        "Keep the SourceTV master connected during hibernation", true, 0.0f, true, 1.0f);

ReadHibernation readHibernation = nullptr;
using UpdateHibernation = void (*)(void*);
using ReservationCookie = std::uint64_t (*)(const void*);
UpdateHibernation updateHibernation = nullptr;
ReservationCookie reservationCookie = nullptr;
void* gameServer = nullptr;
safetyhook::InlineHook hibernationHook;
safetyhook::MidHook botDisconnectHook;
safetyhook::MidHook sourceModDisconnectHook;
CheckSourceTV checkHLTV = nullptr;
CheckSourceTV isSourceModTV = nullptr;
std::uintptr_t nextBot = 0;
std::uintptr_t nextSourceModClient = 0;
bool preservedHLTV = false;
HibernationTransition transition;
IForward* beforeEnter = nullptr;
IForward* afterEnter = nullptr;
IForward* afterExit = nullptr;
IForward* pulse = nullptr;
safetyhook::InlineHook hostFrameHook;
HibernationPulse cadence;

bool OnHostFrame(void* host)
{
    const bool running = hostFrameHook.original<bool (*)(void*)>()(host);
    if (running && cadence.Due(HibernationPulse::Clock::now()) && readHibernation(gameServer))
        pulse->Execute();
    return running;
}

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

void OnHibernationBotDisconnect(safetyhook::Context& context)
{
    if (preserveSourceTV.GetBool() && checkHLTV(reinterpret_cast<const void*>(context.edi))) {
        preservedHLTV = true;
        context.eip = nextBot;
    }
}

void OnSourceModHibernationDisconnect(safetyhook::Context& context)
{
    if (preservedHLTV && isSourceModTV(reinterpret_cast<const void*>(context.esi)))
        context.eip = nextSourceModClient;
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
        [server, original](bool entering) {
            const bool outerPreservedHLTV = std::exchange(preservedHLTV, false);
            original(server, entering);
            preservedHLTV = outerPreservedHLTV;
        },
        [](bool hibernating) {
            cadence.Reset(HibernationPulse::Clock::now());
            (hibernating ? afterEnter : afterExit)->Execute();
        });
}

cell_t NativeIsHibernating(IPluginContext*, const cell_t*)
{
    return readHibernation(gameServer);
}

cell_t NativeIsBlocked(IPluginContext*, const cell_t*)
{
    return transition.IsBlocked(adminBlock.GetBool(), HibernationTransition::Clock::now());
}

cell_t NativeEnter(IPluginContext*, const cell_t*)
{
    if (transition.Busy() || !smutils->IsMapRunning())
        return false;
    if (readHibernation(gameServer))
        return true;
    if (transition.IsBlocked(adminBlock.GetBool(), HibernationTransition::Clock::now())
        || reservationCookie(gameServer))
        return false;

    // Let the engine evaluate clients, policy and post-game delay before the hook.
    updateHibernation(gameServer);
    return readHibernation(gameServer);
}

cell_t NativeExit(IPluginContext* context, const cell_t* params)
{
    const cell_t seconds = params[1];
    if (seconds < 0)
        return context->ThrowNativeError("Wake duration cannot be negative");
    if (transition.Busy() || !smutils->IsMapRunning())
        return false;

    transition.KeepAwake(HibernationTransition::Clock::now(), std::chrono::seconds(seconds));
    OnSetHibernating(gameServer, false);
    return !readHibernation(gameServer);
}

const sp_nativeinfo_t natives[] = {
    {"L4D2_Hibernation_Enter", NativeEnter},
    {"L4D2_Hibernation_Exit", NativeExit},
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
        RegisterSourceTVProtection();
        sharesys->AddNatives(myself, natives);
        sharesys->RegisterLibrary(myself, Library);
        return true;
    }

    void SDK_OnUnload() override
    {
        ReleaseHook();
        if (sourceTVProtectionRegistered_)
            META_UNREGCVAR(&preserveSourceTV);
        sourceTVProtectionRegistered_ = false;
        META_UNREGCVAR(&adminBlock);
    }

private:
    ICvar* cvar_ = nullptr;
    bool sourceTVProtectionRegistered_ = false;

    void PrepareSourceTVProtection(IGameConfig* config, void* target)
    {
        char error[256]{};
        auto isHLTV = reinterpret_cast<CheckSourceTV>(
            ResolveEngineSymbol(config, "CBaseClient::IsHLTV", error, sizeof(error)));
        if (!isHLTV) {
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: %s\n", error);
            return;
        }

        int offset = 0;
        if (!config->GetOffset("CGameServer::HibernationBotDisconnect", &offset)
            || offset < 4 || offset > 0x1e0) {
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: invalid bot disconnect offset\n");
            return;
        }

        const auto entry = static_cast<std::uint8_t*>(target);
        const auto disconnect = entry + offset;
        // Build 10097 branches around the disconnect with EDI holding the client.
        // Reuse that branch so HLTV follows the normal path to the next client.
        constexpr std::uint8_t before[] = {0x84, 0xc0, 0x75, 0xc5};
        constexpr std::uint8_t start[] = {0x8b, 0x07, 0x83, 0xc3, 0x01, 0xc7, 0x44, 0x24, 0x04};
        constexpr std::uint8_t call[] = {0x89, 0x3c, 0x24, 0xff, 0x50, 0x3c};
        constexpr std::uint8_t loop[] = {0x83, 0xc3, 0x01};
        constexpr int skipDistance = 0x3b;
        if (offset < skipDistance || std::memcmp(disconnect - sizeof(before), before, sizeof(before)) != 0
            || std::memcmp(disconnect, start, sizeof(start)) != 0
            || std::memcmp(disconnect + 13, call, sizeof(call)) != 0
            || std::memcmp(disconnect - skipDistance, loop, sizeof(loop)) != 0) {
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: bot disconnect instructions changed\n");
            return;
        }

        auto hook = safetyhook::MidHook::create(disconnect, OnHibernationBotDisconnect,
                                               safetyhook::MidHook::StartDisabled);
        if (!hook) {
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: could not prepare bot disconnect hook\n");
            return;
        }

        checkHLTV = isHLTV;
        nextBot = reinterpret_cast<std::uintptr_t>(disconnect - skipDistance);
        botDisconnectHook = std::move(hook.value());
    }

    void RegisterSourceTVProtection()
    {
        if (!botDisconnectHook)
            return;
        if (cvar_->FindVar(preserveSourceTV.GetName())) {
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: %s is already registered\n",
                           preserveSourceTV.GetName());
            return;
        }

        preserveSourceTV.SetValue(0);
        if (!META_REGCVAR(&preserveSourceTV) || !botDisconnectHook.enable()) {
            META_UNREGCVAR(&preserveSourceTV);
            META_CONPRINTF("[L4D2-HIB] SourceTV protection unavailable: could not register or enable it\n");
            return;
        }
        sourceTVProtectionRegistered_ = true;
        if (!EnableSourceModSlotProtection())
            META_CONPRINTF("[L4D2-HIB] SourceMod HLTV slot protection unavailable for this core binary\n");
    }

    bool EnableSourceModSlotProtection()
    {
        // Locate the actual core loaded by this instance, including custom sm_basepath layouts.
        const auto vtable = *reinterpret_cast<void* const*>(smutils);
        Dl_info module{};
        if (!dladdr(vtable, &module) || !module.dli_fname)
            return false;
        void* core = dlopen(module.dli_fname, RTLD_NOW | RTLD_NOLOAD);
        if (!core)
            return false;
        const auto entry = static_cast<std::uint8_t*>(memutils->ResolveSymbol(
            core, "_ZN13PlayerManager25OnServerHibernationUpdateEb"));
        const auto isTV = reinterpret_cast<CheckSourceTV>(memutils->ResolveSymbol(
            core, "_ZNK7CPlayer10IsSourceTVEv"));
        dlclose(core);
        if (!entry || !isTV)
            return false;

        // The builds use ESI for the CPlayer and branch to the next slot when it is not fake.
        // Use that same branch before either of SourceMod's synthetic disconnect callbacks.
        constexpr std::uint8_t predicate[] = {0x8b, 0x06, 0x89, 0x34, 0x24, 0xff, 0x50, 0x18, 0x84, 0xc0, 0x74};
        constexpr std::uint8_t disconnectCode[] = {
            0x8b, 0x47, 0x48, 0x8b, 0x55, 0xf0, 0x8b, 0x0c, 0x10, 0x01, 0xd0, 0x89, 0x04, 0x24, 0xff, 0x51, 0x0c,
        };
        constexpr std::uint8_t loop7230[] = {0x8b, 0x4d, 0xdc, 0x8d, 0x41, 0x01, 0x3b, 0x4f, 0x50};
        constexpr std::uint8_t loop7255[] = {0x8b, 0x45, 0xe4, 0x3b, 0x47, 0x50, 0x8d, 0x40, 0x01};
        for (const auto offset : {0xa9, 0xbb}) {
            const auto disconnect = entry + offset;
            if (std::memcmp(disconnect - sizeof(predicate) - 1, predicate, sizeof(predicate)) != 0
                || std::memcmp(disconnect, disconnectCode, sizeof(disconnectCode)) != 0)
                continue;
            const auto branch = static_cast<std::int8_t>(disconnect[-1]);
            if (branch != -0x39 && branch != -0x3b)
                continue;
            const auto next = disconnect + branch;
            if (std::memcmp(next, loop7230, sizeof(loop7230)) != 0
                && std::memcmp(next, loop7255, sizeof(loop7255)) != 0)
                continue;

            auto hook = safetyhook::MidHook::create(disconnect, OnSourceModHibernationDisconnect,
                                                   safetyhook::MidHook::StartDisabled);
            if (!hook)
                return false;
            isSourceModTV = isTV;
            nextSourceModClient = reinterpret_cast<std::uintptr_t>(next);
            sourceModDisconnectHook = std::move(hook.value());
            return sourceModDisconnectHook.enable().has_value();
        }
        return false;
    }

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
                    updateHibernation = reinterpret_cast<UpdateHibernation>(
                        ResolveEngineSymbol(config, "CGameServer::UpdateHibernationState", error, maxlen));
                if (updateHibernation)
                    reservationCookie = reinterpret_cast<ReservationCookie>(
                        ResolveEngineSymbol(config, "CBaseServer::GetReservationCookie", error, maxlen));
                if (reservationCookie)
                    target = ResolveEngineSymbol(config, "CGameServer::SetHibernating", error, maxlen);
            }
        }
        void* frame = target ? ResolveEngineSymbol(config, "CDedicatedServerAPI::RunFrame", error, maxlen) : nullptr;
        if (frame)
            PrepareSourceTVProtection(config, target);
        gameconfs->CloseGameConfigFile(config);
        if (!frame)
            return false;

        beforeEnter = forwards->CreateForward("L4D2_OnHibernationEnter_Pre", ET_Event, 0, nullptr);
        afterEnter = forwards->CreateForward("L4D2_OnHibernationEnter_Post", ET_Ignore, 0, nullptr);
        afterExit = forwards->CreateForward("L4D2_OnHibernationExit_Post", ET_Ignore, 0, nullptr);
        pulse = forwards->CreateForward("L4D2_OnHibernationPulse", ET_Ignore, 0, nullptr);
        if (!beforeEnter || !afterEnter || !afterExit || !pulse) {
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
        auto hostHook = safetyhook::InlineHook::create(frame, reinterpret_cast<void*>(&OnHostFrame),
                                                       safetyhook::InlineHook::StartDisabled);
        if (!hostHook) {
            std::snprintf(error, maxlen, "Could not prepare dedicated host frame hook");
            return false;
        }
        hostFrameHook = std::move(hostHook.value());
        cadence.Reset(HibernationPulse::Clock::now());
        if (!hostFrameHook.enable()) {
            std::snprintf(error, maxlen, "Could not enable dedicated host frame hook");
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
        sourceModDisconnectHook.reset();
        botDisconnectHook.reset();
        isSourceModTV = nullptr;
        nextSourceModClient = 0;
        preservedHLTV = false;
        checkHLTV = nullptr;
        nextBot = 0;
        hostFrameHook.reset();
        hibernationHook.reset();
        for (IForward* forward : {beforeEnter, afterEnter, afterExit, pulse}) {
            if (forward)
                forwards->ReleaseForward(forward);
        }
        beforeEnter = afterEnter = afterExit = pulse = nullptr;
        gameServer = nullptr;
        readHibernation = nullptr;
        updateHibernation = nullptr;
        reservationCookie = nullptr;
        transition = {};
    }
};

HibernationExtension extension;

} // namespace

SDKExtension* g_pExtensionIface = &extension;

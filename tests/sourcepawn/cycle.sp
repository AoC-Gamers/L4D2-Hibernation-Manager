#include <sourcemod>
#include <l4d2_hibernation>

public Plugin myinfo =
{
    name = "Hibernation DEV cycle",
    author = "AoC-Gamers",
    description = "One-shot probe, load manually on an empty test server",
    version = "0.3.0"
};

enum Stage { Waiting, Timed, Sleeping, Manual, Done }
Stage g_Stage;
float g_Start;
int g_LastSecond;

public void L4D2_OnHibernationPulse()
{
    if (g_Stage == Waiting)
    {
        g_Stage = Timed;
        g_Start = GetEngineTime();
        bool woke = L4D2_Hibernation_Exit(5);
        bool extended = L4D2_Hibernation_Exit(15);
        bool shorter = L4D2_Hibernation_Exit(2);
        bool slept = L4D2_Hibernation_Enter();
        PrintToServer("[cycle] exit5=%d exit15=%d exit2=%d earlyEnter=%d", woke, extended, shorter, slept);
    }
    else if (g_Stage == Sleeping)
    {
        g_Stage = Manual;
        bool woke = L4D2_Hibernation_Exit();
        bool slept = L4D2_Hibernation_Enter();
        PrintToServer("[cycle] exit0=%d manualEnter=%d asleep=%d", woke, slept, L4D2_Hibernation_IsHibernating());
        g_Stage = Done;
    }
}

public void OnGameFrame()
{
    if (g_Stage != Timed)
        return;
    float elapsed = GetEngineTime() - g_Start;
    int second = RoundToFloor(elapsed);
    if (second > g_LastSecond && second <= 20)
    {
        g_LastSecond = second;
        PrintToServer("[cycle] elapsed=%.3f blocked=%d asleep=%d", elapsed,
                      L4D2_Hibernation_IsBlocked(), L4D2_Hibernation_IsHibernating());
    }
}

public void L4D2_OnHibernationExit_Post()
{
    PrintToServer("[cycle] exit_post blocked=%d", L4D2_Hibernation_IsBlocked());
}

public void L4D2_OnHibernationEnter_Post()
{
    if (g_Stage == Timed)
    {
        PrintToServer("[cycle] autoEnter=%.3f", GetEngineTime() - g_Start);
        g_Stage = Sleeping;
    }
}

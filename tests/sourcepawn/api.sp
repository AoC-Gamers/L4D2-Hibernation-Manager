#include <sourcemod>
#undef REQUIRE_EXTENSIONS
#include <l4d2_hibernation>

public Plugin myinfo =
{
    name = "L4D2 Hibernation API Test",
    author = "AoC-Gamers",
    description = "Compile the public forwards and natives",
    version = "0.1.0"
};

public Action L4D2_OnHibernationEnter_Pre()
{
    return L4D2_Hibernation_IsBlocked() ? Plugin_Handled : Plugin_Continue;
}

public void L4D2_OnHibernationEnter_Post()
{
    PrintToServer("Hibernating: %d", L4D2_Hibernation_IsHibernating());
}

public void L4D2_OnHibernationExit_Post()
{
    PrintToServer("Hibernating: %d", L4D2_Hibernation_IsHibernating());
}

public void L4D2_OnHibernationPulse()
{
    PrintToServer("Sleeping pulse");
}

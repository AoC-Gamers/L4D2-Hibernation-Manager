#if defined _l4d2_hibernation_included
    #endinput
#endif
#define _l4d2_hibernation_included

/** Returns the current hibernation state of the dedicated server. */
native bool L4D2_Hibernation_IsHibernating();

/** Reports a manual block or an active delay after a plugin veto. */
native bool L4D2_Hibernation_IsBlocked();

/** Runs before entering hibernation. Return Plugin_Handled to defer this attempt. */
forward Action L4D2_OnHibernationEnter_Pre();

/** Runs after the engine has entered hibernation. */
forward void L4D2_OnHibernationEnter_Post();

/** Runs after the engine has left hibernation, during connection handling in some cases. */
forward void L4D2_OnHibernationExit_Post();

public Extension __ext_l4d2_hibernation =
{
    name = "L4D2 Hibernation Control",
    file = "l4d2_hibernation.ext.2.l4d2",
    autoload = 0,
#if defined REQUIRE_EXTENSIONS
    required = 1,
#else
    required = 0,
#endif
};

#if !defined REQUIRE_EXTENSIONS
public void __ext_l4d2_hibernation_SetNTVOptional()
{
    MarkNativeAsOptional("L4D2_Hibernation_IsHibernating");
    MarkNativeAsOptional("L4D2_Hibernation_IsBlocked");
}
#endif

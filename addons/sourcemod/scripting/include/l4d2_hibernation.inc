#if defined _l4d2_hibernation_included
    #endinput
#endif
#define _l4d2_hibernation_included

#define L4D2_HIBERNATION_LIBRARY "l4d2_hibernation"

/**
 * Reads the dedicated server's current hibernation state.
 *
 * @return True if the server is hibernating, false if it is awake.
 */
native bool L4D2_Hibernation_IsHibernating();

/**
 * Checks whether new attempts to enter hibernation are currently blocked.
 *
 * @return True while the manual block or the delay after a plugin veto is active.
 */
native bool L4D2_Hibernation_IsBlocked();

/**
 * Called before the engine enters hibernation, while it can still run plugin work.
 * An active manual block or veto delay skips this forward.
 *
 * @return Plugin_Continue or Plugin_Changed to allow this attempt.
 *         Plugin_Handled or Plugin_Stop to defer it.
 */
forward Action L4D2_OnHibernationEnter_Pre();

/**
 * Called after the engine has entered hibernation and finished its cleanup.
 */
forward void L4D2_OnHibernationEnter_Post();

/**
 * Called after the engine has left hibernation. A client that prompted the
 * wakeup may still be connecting.
 */
forward void L4D2_OnHibernationExit_Post();

/** Main thread, at most once per second while asleep. No catch-up. */
forward void L4D2_OnHibernationPulse();

public Extension __ext_l4d2_hibernation =
{
    name = "L4D2 Hibernation Manager",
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

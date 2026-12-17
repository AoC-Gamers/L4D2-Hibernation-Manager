#include "transition.h"

#include <cassert>
#include <chrono>
#include <vector>

using namespace std::chrono_literals;

int main()
{
    HibernationTransition policy;
    auto now = HibernationTransition::Clock::time_point{};
    HibernationPulse pulse;
    pulse.Reset(now);
    assert(!pulse.Due(now + 999ms));
    assert(pulse.Due(now + 1s));
    assert(pulse.Due(now + 8s));
    assert(!pulse.Due(now + 8s));
    pulse.Reset(now + 8500ms);
    assert(!pulse.Due(now + 9s));
    assert(pulse.Due(now + 9500ms));
    bool asleep = false;
    bool adminBlocks = false;
    bool pluginAllows = false;
    int questions = 0;
    int engineCalls = 0;
    std::vector<bool> transitions;

    auto read = [&] { return asleep; };
    auto manualBlock = [&] { return adminBlocks; };
    auto pre = [&] { assert(policy.Busy()); ++questions; return pluginAllows; };
    auto post = [&](bool state) { assert(policy.Busy()); transitions.push_back(state); };
    auto apply = [&](bool state) { ++engineCalls; asleep = state; };
    auto run = [&](bool requested) { policy.Run(requested, now, read, manualBlock, pre, apply, post); };

    adminBlocks = true;
    run(true);
    assert(questions == 0 && engineCalls == 0 && policy.IsBlocked(adminBlocks, now));

    adminBlocks = false;
    run(true);
    assert(questions == 1 && engineCalls == 0 && transitions.empty());
    now += 100ms;
    pluginAllows = true;
    run(true);
    assert(questions == 1 && !asleep && policy.IsBlocked(adminBlocks, now));

    now += 150ms;
    run(true);
    run(true);
    assert(questions == 2 && engineCalls == 1 && asleep);
    assert((transitions == std::vector<bool>{true}));

    adminBlocks = true;
    run(false);
    assert(questions == 2 && engineCalls == 2 && !asleep);
    assert((transitions == std::vector<bool>{true, false}));

    adminBlocks = false;
    auto preBlocksByCvar = [&] {
        adminBlocks = true;
        return true;
    };
    policy.Run(true, now, read, manualBlock, preBlocksByCvar, apply, post);
    assert(!asleep && engineCalls == 2 && transitions.size() == 2);

    // A cleanup callback can cause the engine to run the opposite transition.
    adminBlocks = false;
    auto enterThenWake = [&](bool state) {
        apply(state);
        policy.Run(false, now, read, manualBlock, pre, apply, post);
    };
    policy.Run(true, now, read, manualBlock, pre, enterThenWake, post);
    assert(!asleep && engineCalls == 4 && questions == 3 && transitions.size() == 2);

    // A timed wake survives shorter requests and extends from the latest call.
    assert(!policy.Busy());
    policy.KeepAwake(now, 15s);
    policy.KeepAwake(now + 2s, 3s);
    policy.KeepAwake(now + 3s, 0s);
    assert(policy.IsBlocked(false, now + 14999ms));
    assert(!policy.IsBlocked(false, now + 15s));
    policy.KeepAwake(now + 10s, 10s);
    now += 19999ms;
    run(true);
    assert(!asleep && questions == 3);
    now += 1ms;
    run(true);
    assert(asleep && questions == 4 && !policy.Busy());
    assert(policy.IsBlocked(true, now));
    run(false);
    assert(!asleep && !policy.IsBlocked(false, now));
}

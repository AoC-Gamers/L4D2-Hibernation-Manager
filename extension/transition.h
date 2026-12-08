#pragma once

#include <chrono>

class HibernationTransition {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto RetryInterval = std::chrono::milliseconds(250);

    bool IsBlocked(bool adminBlock, Clock::time_point now) const
    {
        return adminBlock || now < retryAfter_;
    }

    template <typename ReadState, typename AdminBlocked, typename Request, typename Apply, typename Notify>
    void Run(bool requested, Clock::time_point now, ReadState read, AdminBlocked adminBlocked,
             Request allowEnter, Apply apply, Notify notify)
    {
        const bool before = read();
        if (phase_ == Phase::Applying) {
            apply(requested);
            return;
        }
        if (phase_ == Phase::Consulting || requested == before)
            return;

        if (requested) {
            if (IsBlocked(adminBlocked(), now))
                return;
            phase_ = Phase::Consulting;
            const bool allowed = allowEnter();
            phase_ = Phase::Idle;
            if (!allowed) {
                retryAfter_ = now + RetryInterval;
                return;
            }
            if (adminBlocked())
                return;
        }

        phase_ = Phase::Applying;
        apply(requested);
        phase_ = Phase::Idle;
        const bool after = read();
        if (before != after) {
            retryAfter_ = Clock::time_point::min();
            notify(after);
        }
    }

private:
    enum class Phase { Idle, Consulting, Applying };

    Phase phase_ = Phase::Idle;
    Clock::time_point retryAfter_ = Clock::time_point::min();
};

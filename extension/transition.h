#pragma once

#include <chrono>

class HibernationTransition {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto RetryInterval = std::chrono::milliseconds(250);

    bool IsBlocked(bool adminBlock, Clock::time_point now) const
    {
        return adminBlock || now < retryAfter_ || now < awakeUntil_;
    }

    bool Busy() const { return phase_ != Phase::Idle || notifying_; }

    void KeepAwake(Clock::time_point now, std::chrono::seconds duration)
    {
        const auto deadline = now + duration;
        if (duration.count() > 0 && deadline > awakeUntil_)
            awakeUntil_ = deadline;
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
            const bool nested = notifying_;
            notifying_ = true;
            notify(after);
            notifying_ = nested;
        }
    }

private:
    enum class Phase { Idle, Consulting, Applying };

    bool notifying_ = false;
    Clock::time_point awakeUntil_ = Clock::time_point::min();
    Phase phase_ = Phase::Idle;
    Clock::time_point retryAfter_ = Clock::time_point::min();
};

// Driven by the dedicated host, independent of simulation ticks.
class HibernationPulse {
public:
    using Clock = std::chrono::steady_clock;

    void Reset(Clock::time_point now) { next_ = now + std::chrono::seconds(1); }

    bool Due(Clock::time_point now)
    {
        if (now < next_) return false;
        Reset(now); // Never replay missed pulses after a stall.
        return true;
    }
private:
    Clock::time_point next_{};
};

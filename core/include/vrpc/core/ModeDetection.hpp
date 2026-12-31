#pragma once

#include <chrono>
#include <cstdint>

namespace vrpc::core
{
    using ModeClock =
        std::chrono::steady_clock;

    struct CpuModeState
    {
        bool active =
            false;

        ModeClock::time_point
            candidateStartedAt =
                ModeClock::time_point::min();

        ModeClock::time_point
            recoveryStartedAt =
                ModeClock::time_point::min();
    };

    struct VisualBalanceState
    {
        bool active =
            false;

        ModeClock::time_point
            candidateStartedAt =
                ModeClock::time_point::min();

        ModeClock::time_point
            recoveryStartedAt =
                ModeClock::time_point::min();
    };

    struct LoadingScreenState
    {
        bool active =
            false;

        bool targetApplied =
            false;

        ModeClock::time_point
            candidateStartedAt =
                ModeClock::time_point::min();

        ModeClock::time_point
            lastCandidateSeenAt =
                ModeClock::time_point::min();

        ModeClock::time_point
            recoveryEndsAt =
                ModeClock::time_point::min();

        std::uint64_t detectionCount =
            0;
    };

    struct DashboardModeState
    {
        bool previouslyVisible =
            false;

        ModeClock::time_point
            recoveryEndsAt =
                ModeClock::time_point::min();
    };

    struct VramModeState
    {
        bool active =
            false;

        bool forced =
            false;

        ModeClock::time_point
            forcedUntil =
                ModeClock::time_point::min();
    };
}
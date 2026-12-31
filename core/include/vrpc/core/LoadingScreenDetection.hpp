#pragma once

#include <chrono>
#include <cmath>

namespace vrpc::core
{
    struct LoadingScreenDetection
    {
        using Clock = std::chrono::steady_clock;

        bool active = false;

        // Require valid scene timing before detecting
        // a transition into invalid measurements.
        bool hasSeenValidSceneGpu = false;

        Clock::time_point invalidStartedAt =
            Clock::time_point::min();

        Clock::time_point recoveryStartedAt =
            Clock::time_point::min();

        static constexpr auto invalidDuration =
            std::chrono::milliseconds(500);

        static constexpr auto recoveryDuration =
            std::chrono::milliseconds(500);

        void reset()
        {
            active = false;
            hasSeenValidSceneGpu = false;

            invalidStartedAt =
                Clock::time_point::min();

            recoveryStartedAt =
                Clock::time_point::min();
        }

        void update(
            double sceneGpuMs,
            Clock::time_point now)
        {
            const bool valid =
                std::isfinite(sceneGpuMs) &&
                sceneGpuMs > 0.0;

            // ------------------------------------------------
            // Normal operation
            // ------------------------------------------------

            if (!active)
            {
                if (valid)
                {
                    hasSeenValidSceneGpu = true;

                    invalidStartedAt =
                        Clock::time_point::min();

                    return;
                }

                // Don't detect loading before we've
                // observed normal scene rendering.
                if (!hasSeenValidSceneGpu)
                {
                    return;
                }

                if (
                    invalidStartedAt ==
                        Clock::time_point::min())
                {
                    invalidStartedAt = now;
                }

                if (
                    now - invalidStartedAt >=
                        invalidDuration)
                {
                    active = true;

                    recoveryStartedAt =
                        Clock::time_point::min();
                }

                return;
            }

            // ------------------------------------------------
            // Loading Screen Mode active
            // ------------------------------------------------

            if (valid)
            {
                if (
                    recoveryStartedAt ==
                        Clock::time_point::min())
                {
                    recoveryStartedAt = now;
                }

                if (
                    now - recoveryStartedAt >=
                        recoveryDuration)
                {
                    // Loading appears to have finished.
                    active = false;

                    invalidStartedAt =
                        Clock::time_point::min();

                    recoveryStartedAt =
                        Clock::time_point::min();
                }
            }
            else
            {
                // Invalid measurements continue.
                // Cancel any pending recovery.
                recoveryStartedAt =
                    Clock::time_point::min();
            }
        }
    };
}
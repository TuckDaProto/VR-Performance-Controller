#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace vrpc::core
{
    enum class PredictionConfidence
    {
        Low,
        Medium,
        High
    };

    struct AdaptivePrediction
    {
        double fixedGpuMs = 0.0;
        double gpuMsPerScale = 0.0;

        bool trained = false;

        std::size_t observations = 0;

        double averagePredictionError = 1.0;

        double lastPredictionError = 0.0;

        int consecutiveAccuratePredictions = 0;

        int consecutiveBadPredictions = 0;

        bool confidenceInitialized = false;

        void reset()
        {
            fixedGpuMs = 0.0;
            gpuMsPerScale = 0.0;

            trained = false;
            observations = 0;

            averagePredictionError = 1.0;
            lastPredictionError = 0.0;

            consecutiveAccuratePredictions = 0;
            consecutiveBadPredictions = 0;

            confidenceInitialized = false;
        }

        bool observe(
            double previousScale,
            double previousGpuMs,
            double currentScale,
            double currentGpuMs)
        {
            if (
                !std::isfinite(previousScale) ||
                !std::isfinite(previousGpuMs) ||
                !std::isfinite(currentScale) ||
                !std::isfinite(currentGpuMs) ||
                previousScale <= 0.0 ||
                currentScale <= 0.0 ||
                previousGpuMs <= 0.0 ||
                currentGpuMs <= 0.0)
            {
                return false;
            }

            const double scaleDifference =
                currentScale - previousScale;

            // Ignore changes too small to estimate reliably.
            if (std::abs(scaleDifference) < 0.05)
            {
                return false;
            }

            const double measuredSlope =
                (currentGpuMs - previousGpuMs) /
                scaleDifference;

            // Reject physically implausible or noisy slopes.
            if (
                !std::isfinite(measuredSlope) ||
                measuredSlope <= 0.0 ||
                measuredSlope > 100.0)
            {
                return false;
            }

            const double measuredFixedGpuMs =
                currentGpuMs -
                measuredSlope * currentScale;

            if (
                !std::isfinite(measuredFixedGpuMs) ||
                measuredFixedGpuMs < 0.0)
            {
                return false;
            }

            if (trained)
            {
                const double expectedGpuMs =
                    predictGpuMs(currentScale);

                if (expectedGpuMs > 0.0)
                {
                    const double predictionError =
                        std::abs(
                            expectedGpuMs - currentGpuMs)
                        / currentGpuMs;

                    // Don't learn from major unexplained deviations.
                    if (predictionError > 0.35)
                    {
                        return false;
                    }
                }
            }

            // Larger resolution changes provide a stronger
            // signal about GPU scaling behavior.
            const double absoluteScaleDifference =
                std::abs(scaleDifference);

            const double learningRate =
                std::clamp(
                    absoluteScaleDifference * 0.20,
                    0.05,
                    0.30);

            if (!trained)
            {
                fixedGpuMs = measuredFixedGpuMs;
                gpuMsPerScale = measuredSlope;

                trained = true;
            }
            else
            {
                // Weighted exponential moving average.
                fixedGpuMs =
                    fixedGpuMs * (1.0 - learningRate) +
                    measuredFixedGpuMs * learningRate;

                gpuMsPerScale =
                    gpuMsPerScale * (1.0 - learningRate) +
                    measuredSlope * learningRate;
            }

            ++observations;
            return true;
        }

        double predictGpuMs(double scale) const
        {
            if (
                !trained ||
                !std::isfinite(scale) ||
                scale <= 0.0)
            {
                return 0.0;
            }

            return
                fixedGpuMs +
                gpuMsPerScale * scale;
        }

        double predictScale(
            double targetGpuMs,
            double currentScale,
            double maximumScale) const
        {
            if (
                !trained ||
                !std::isfinite(targetGpuMs) ||
                targetGpuMs <= 0.0 ||
                !std::isfinite(currentScale) ||
                currentScale <= 0.0 ||
                !std::isfinite(maximumScale) ||
                maximumScale <= currentScale ||
                gpuMsPerScale <= 0.0)
            {
                return currentScale;
            }

            const double predictedScale =
                (targetGpuMs - fixedGpuMs) /
                gpuMsPerScale;

            if (!std::isfinite(predictedScale))
            {
                return currentScale;
            }

            return std::clamp(
                predictedScale,
                currentScale,
                maximumScale);
        }

        void recordPredictionAccuracy(
            double predictedGpuMs,
            double actualGpuMs)
        {
            if (
                !std::isfinite(predictedGpuMs) ||
                !std::isfinite(actualGpuMs) ||
                predictedGpuMs <= 0.0 ||
                actualGpuMs <= 0.0)
            {
                return;
            }

            const double error =
                std::abs(
                    predictedGpuMs - actualGpuMs)
                / actualGpuMs;

            lastPredictionError = error;

            if (error >= 0.25)
            {
                invalidateConfidence();
                return;
            }

            constexpr double learningRate = 0.25;

            if (!confidenceInitialized)
            {
                averagePredictionError = error;
                confidenceInitialized = true;
            }
            else
            {
                averagePredictionError =
                    averagePredictionError *
                        (1.0 - learningRate) +
                    error * learningRate;
            }

            if (error <= 0.10)
            {
                ++consecutiveAccuratePredictions;
                consecutiveBadPredictions = 0;
            }
            else if (error >= 0.20)
            {
                consecutiveBadPredictions++;
                consecutiveAccuratePredictions = 0;
            }
            else
            {
                consecutiveAccuratePredictions = 0;
                consecutiveBadPredictions = 0;
            }
        }

        PredictionConfidence confidence() const
        {
            if (
                !trained ||
                !confidenceInitialized ||
                observations < 2 ||
                consecutiveBadPredictions >= 2)
            {
                return PredictionConfidence::Low;
            }

            if (
                observations >= 3 &&
                consecutiveAccuratePredictions >= 3 &&
                averagePredictionError <= 0.10)
            {
                return PredictionConfidence::High;
            }

            if (
                averagePredictionError <= 0.20)
            {
                return PredictionConfidence::Medium;
            }

            return PredictionConfidence::Low;
        }

        void invalidateConfidence()
        {
            averagePredictionError = 1.0;

            consecutiveAccuratePredictions = 0;
            consecutiveBadPredictions = 0;

            confidenceInitialized = false;
        }

        void observeStablePerformance(
            double currentScale,
            double actualGpuMs)
        {
            if (
                !trained ||
                !std::isfinite(currentScale) ||
                !std::isfinite(actualGpuMs) ||
                currentScale <= 0.0 ||
                actualGpuMs <= 0.0)
            {
                return;
            }

            const double predictedGpuMs =
                predictGpuMs(currentScale);

            if (predictedGpuMs <= 0.0)
            {
                return;
            }

            recordPredictionAccuracy(
                predictedGpuMs,
                actualGpuMs);
        }
    };
}
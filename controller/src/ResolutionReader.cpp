#include <vrpc/ResolutionReader.hpp>

#include <cmath>

namespace
{
    constexpr const char*
        steamVrSection =
            "steamvr";

    constexpr const char*
        supersampleScaleKey =
            "supersampleScale";

    constexpr const char*
        supersampleManualOverrideKey =
            "supersampleManualOverride";

    bool validScale(
        double scale)
    {
        return
            std::isfinite(scale) &&
            scale > 0.0 &&
            scale <= 100.0;
    }

    std::uint32_t calculateBaseDimension(
        std::uint32_t scaledDimension,
        double scale)
    {
        if (
            scaledDimension == 0 ||
            !validScale(scale)
        )
        {
            return 0;
        }

        return
            static_cast<std::uint32_t>(
                std::lround(
                    static_cast<double>(
                        scaledDimension) /
                    std::sqrt(scale)));
    }

    std::uint32_t calculateScaledDimension(
        std::uint32_t baseDimension,
        double scale)
    {
        if (
            baseDimension == 0 ||
            !validScale(scale)
        )
        {
            return 0;
        }

        return
            static_cast<std::uint32_t>(
                std::lround(
                    static_cast<double>(
                        baseDimension) *
                    std::sqrt(scale)));
    }
}

namespace vrpc
{
    ResolutionReader::ResolutionReader(
        vr::IVRSettings* settings,
        std::uint32_t initialRecommendedWidth,
        std::uint32_t initialRecommendedHeight)
        : settings_(
            settings)
    {
        if (settings_ == nullptr)
        {
            return;
        }

        vr::EVRSettingsError scaleError =
            vr::VRSettingsError_None;

        const float initialScale =
            settings_->GetFloat(
                steamVrSection,
                supersampleScaleKey,
                &scaleError);

        if (
            scaleError !=
                vr::VRSettingsError_None ||
            !validScale(
                initialScale)
        )
        {
            /*
                If scale cannot be read, use the recommendation
                as the base rather than inventing a conversion.
            */
            baseWidth_ =
                initialRecommendedWidth;

            baseHeight_ =
                initialRecommendedHeight;

            return;
        }

        baseWidth_ =
            calculateBaseDimension(
                initialRecommendedWidth,
                initialScale);

        baseHeight_ =
            calculateBaseDimension(
                initialRecommendedHeight,
                initialScale);
    }

    ResolutionState ResolutionReader::read() const
    {
        ResolutionState result;

        result.baseWidth =
            baseWidth_;

        result.baseHeight =
            baseHeight_;

        if (settings_ == nullptr)
        {
            result.status =
                "SteamVR settings are unavailable.";

            return result;
        }

        vr::EVRSettingsError overrideError =
            vr::VRSettingsError_None;

        result.manualOverride =
            settings_->GetBool(
                steamVrSection,
                supersampleManualOverrideKey,
                &overrideError);

        vr::EVRSettingsError scaleError =
            vr::VRSettingsError_None;

        const float configuredScale =
            settings_->GetFloat(
                steamVrSection,
                supersampleScaleKey,
                &scaleError);

        if (
            scaleError !=
                vr::VRSettingsError_None ||
            !validScale(
                configuredScale)
        )
        {
            result.status =
                result.manualOverride
                    ? "The manual SteamVR scale could not be read."
                    : "SteamVR is using automatic resolution.";

            return result;
        }

        result.scaleAvailable =
            true;

        result.scale =
            static_cast<double>(
                configuredScale);

        result.scalePercent =
            result.scale *
            100.0;

        result.currentWidth =
            calculateScaledDimension(
                baseWidth_,
                result.scale);

        result.currentHeight =
            calculateScaledDimension(
                baseHeight_,
                result.scale);

        result.status =
            result.manualOverride
                ? "Manual SteamVR resolution scale detected."
                : "SteamVR resolution scale detected.";

        return result;
    }

    std::uint32_t ResolutionReader::baseWidth() const
    {
        return baseWidth_;
    }

    std::uint32_t ResolutionReader::baseHeight() const
    {
        return baseHeight_;
    }
}
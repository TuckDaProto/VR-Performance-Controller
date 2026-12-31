#include <vrpc/ResolutionBackend.hpp>

#include <algorithm>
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
            scale >= 0.01 &&
            scale <= 100.0;
    }

    std::string settingsErrorText(
        vr::IVRSettings* settings,
        vr::EVRSettingsError error)
    {
        if (settings == nullptr)
        {
            return
                "SteamVR settings are unavailable.";
        }

        const char* text =
            settings->GetSettingsErrorNameFromEnum(
                error);

        return
            text != nullptr
                ? text
                : "Unknown SteamVR settings error.";
    }
}

namespace vrpc
{
    ResolutionBackend::ResolutionBackend(
        vr::IVRSettings* settings,
        bool writesEnabled)
        : settings_(
            settings),
          writesEnabled_(
            writesEnabled)
    {
    }

    bool ResolutionBackend::initialize(
        std::string& message)
    {
        initialized_ =
            false;

        if (settings_ == nullptr)
        {
            message =
                "SteamVR settings are unavailable.";

            return false;
        }

        if (
            !readManualOverride(
                originalManualOverride_,
                message)
        )
        {
            return false;
        }

        if (
            !readScale(
                originalScale_,
                message)
        )
        {
            return false;
        }

        initialized_ =
            true;

        message =
            writesEnabled_
                ? "Resolution backend initialized with writes enabled."
                : "Resolution backend initialized in simulation mode.";

        return true;
    }

    bool ResolutionBackend::writesEnabled() const
    {
        return writesEnabled_;
    }

    bool ResolutionBackend::initialized() const
    {
        return initialized_;
    }

    double ResolutionBackend::originalScale() const
    {
        return originalScale_;
    }

    double ResolutionBackend::currentScale() const
    {
        double scale =
            0.0;

        std::string ignoredMessage;

        return
            readScale(
                scale,
                ignoredMessage)
                ? scale
                : 0.0;
    }

    bool ResolutionBackend::readScale(
        double& scale,
        std::string& message) const
    {
        vr::EVRSettingsError error =
            vr::VRSettingsError_None;

        const float value =
            settings_->GetFloat(
                steamVrSection,
                supersampleScaleKey,
                &error);

        if (
            error !=
                vr::VRSettingsError_None
        )
        {
            message =
                "Could not read SteamVR scale: " +
                settingsErrorText(
                    settings_,
                    error);

            return false;
        }

        if (
            !validScale(
                value)
        )
        {
            message =
                "SteamVR returned an invalid resolution scale.";

            return false;
        }

        scale =
            static_cast<double>(
                value);

        return true;
    }

    bool ResolutionBackend::readManualOverride(
        bool& enabled,
        std::string& message) const
    {
        vr::EVRSettingsError error =
            vr::VRSettingsError_None;

        enabled =
            settings_->GetBool(
                steamVrSection,
                supersampleManualOverrideKey,
                &error);

        if (
            error !=
                vr::VRSettingsError_None
        )
        {
            message =
                "Could not read SteamVR manual override: " +
                settingsErrorText(
                    settings_,
                    error);

            return false;
        }

        return true;
    }

    bool ResolutionBackend::applyScale(
        double scale,
        std::string& message)
    {
        if (!initialized_)
        {
            message =
                "Resolution backend is not initialized.";

            return false;
        }

        if (!validScale(scale))
        {
            message =
                "The requested SteamVR scale is invalid.";

            return false;
        }

        if (!writesEnabled_)
        {
            message =
                "Simulation only: would set SteamVR scale to " +
                std::to_string(
                    scale * 100.0) +
                "%.";

            return true;
        }

        vr::EVRSettingsError overrideError =
            vr::VRSettingsError_None;

        settings_->SetBool(
            steamVrSection,
            supersampleManualOverrideKey,
            true,
            &overrideError);

        if (
            overrideError !=
                vr::VRSettingsError_None
        )
        {
            message =
                "Could not enable manual resolution override: " +
                settingsErrorText(
                    settings_,
                    overrideError);

            return false;
        }

        vr::EVRSettingsError scaleError =
            vr::VRSettingsError_None;

        settings_->SetFloat(
            steamVrSection,
            supersampleScaleKey,
            static_cast<float>(
                scale),
            &scaleError);

        if (
            scaleError !=
                vr::VRSettingsError_None
        )
        {
            message =
                "Could not set SteamVR scale: " +
                settingsErrorText(
                    settings_,
                    scaleError);

            return false;
        }

        double readBackScale =
            0.0;

        if (
            !readScale(
                readBackScale,
                message)
        )
        {
            return false;
        }

        constexpr double tolerance =
            0.0005;

        if (
            std::abs(
                readBackScale -
                scale) >
            tolerance
        )
        {
            message =
                "SteamVR did not retain the requested scale.";

            return false;
        }

        message =
            "SteamVR scale changed and verified.";

        return true;
    }

    bool ResolutionBackend::restore(
        std::string& message)
    {
        if (!initialized_)
        {
            message =
                "Resolution backend was not initialized.";

            return false;
        }

        if (!writesEnabled_)
        {
            message =
                "Simulation mode did not change SteamVR settings.";

            return true;
        }

        vr::EVRSettingsError scaleError =
            vr::VRSettingsError_None;

        settings_->SetFloat(
            steamVrSection,
            supersampleScaleKey,
            static_cast<float>(
                originalScale_),
            &scaleError);

        if (
            scaleError !=
                vr::VRSettingsError_None
        )
        {
            message =
                "Could not restore the original scale: " +
                settingsErrorText(
                    settings_,
                    scaleError);

            return false;
        }

        vr::EVRSettingsError overrideError =
            vr::VRSettingsError_None;

        settings_->SetBool(
            steamVrSection,
            supersampleManualOverrideKey,
            originalManualOverride_,
            &overrideError);

        if (
            overrideError !=
                vr::VRSettingsError_None
        )
        {
            message =
                "The scale was restored, but the original "
                "manual-override state could not be restored.";

            return false;
        }

        double restoredScale =
            0.0;

        if (
            !readScale(
                restoredScale,
                message)
        )
        {
            return false;
        }

        constexpr double restoreTolerance =
            0.0005;

        if (
            std::abs(
                restoredScale -
                originalScale_) >
            restoreTolerance
        )
        {
            message =
                "SteamVR did not retain the restored scale.";

            return false;
        }

        bool restoredManualOverride =
            false;

        if (
            !readManualOverride(
                restoredManualOverride,
                message)
        )
        {
            return false;
        }

        if (
            restoredManualOverride !=
                originalManualOverride_
        )
        {
            message =
                "SteamVR did not retain the restored "
                "manual-override state.";

            return false;
        }

        message =
            "Original SteamVR resolution settings restored and verified.";

        return true;
    }
}
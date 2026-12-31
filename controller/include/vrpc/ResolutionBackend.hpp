#pragma once

#include <openvr.h>

#include <string>

namespace vrpc
{
    class ResolutionBackend
    {
    public:
        ResolutionBackend(
            vr::IVRSettings* settings,
            bool writesEnabled);

        bool initialize(
            std::string& message);

        [[nodiscard]]
        bool writesEnabled() const;

        [[nodiscard]]
        bool initialized() const;

        [[nodiscard]]
        double originalScale() const;

        [[nodiscard]]
        double currentScale() const;

        bool applyScale(
            double scale,
            std::string& message);

        bool restore(
            std::string& message);

    private:
        bool readScale(
            double& scale,
            std::string& message) const;

        bool readManualOverride(
            bool& enabled,
            std::string& message) const;

        vr::IVRSettings* settings_ =
            nullptr;

        bool writesEnabled_ =
            false;

        bool initialized_ =
            false;

        bool originalManualOverride_ =
            false;

        double originalScale_ =
            0.0;
    };
}
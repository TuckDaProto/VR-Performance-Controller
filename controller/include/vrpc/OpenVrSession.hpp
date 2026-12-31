#pragma once

#include <openvr.h>

#include <string>

namespace vrpc
{
    class OpenVrSession
    {
    public:
        OpenVrSession() = default;

        ~OpenVrSession();

        OpenVrSession(
            const OpenVrSession&) = delete;

        OpenVrSession& operator=(
            const OpenVrSession&) = delete;

        bool connect(
            std::string& errorMessage);

        void disconnect();

        [[nodiscard]]
        bool connected() const;

        [[nodiscard]]
        vr::IVRSystem* system() const;

        [[nodiscard]]
        vr::IVRCompositor* compositor() const;

        [[nodiscard]]
        vr::IVRSettings* settings() const;

        [[nodiscard]]
        vr::IVRApplications* applications() const;

        [[nodiscard]]
        vr::IVROverlay* overlay() const;

    private:
        vr::IVRSystem* system_ =
            nullptr;

        vr::IVRCompositor* compositor_ =
            nullptr;

        vr::IVRSettings* settings_ =
            nullptr;

        vr::IVRApplications* applications_ =
            nullptr;

        vr::IVROverlay* overlay_ =
            nullptr;
    };
}
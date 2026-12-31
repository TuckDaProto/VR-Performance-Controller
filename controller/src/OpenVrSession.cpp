#include <vrpc/OpenVrSession.hpp>

namespace vrpc
{
    OpenVrSession::~OpenVrSession()
    {
        disconnect();
    }

    bool OpenVrSession::connect(
        std::string& errorMessage)
    {
        disconnect();

        vr::EVRInitError error =
            vr::VRInitError_None;

        system_ =
            vr::VR_Init(
                &error,
                vr::VRApplication_Background);

        if (
            error != vr::VRInitError_None ||
            system_ == nullptr
        )
        {
            system_ =
                nullptr;

            const char* description =
                vr::VR_GetVRInitErrorAsEnglishDescription(
                    error);

            errorMessage =
                description != nullptr
                    ? description
                    : "SteamVR is unavailable.";

            return false;
        }

        compositor_ =
            vr::VRCompositor();

        settings_ =
            vr::VRSettings();

        applications_ =
            vr::VRApplications();

        overlay_ =
            vr::VROverlay();    

        if (compositor_ == nullptr)
        {
            errorMessage =
                "SteamVR compositor is unavailable.";

            disconnect();

            return false;
        }

        if (settings_ == nullptr)
        {
            errorMessage =
                "SteamVR settings are unavailable.";

            disconnect();

            return false;
        }

        if (applications_ == nullptr)
        {
            errorMessage =
                "SteamVR applications interface is unavailable.";

            disconnect();

            return false;
        }

        if (overlay_ == nullptr)
        {
            errorMessage =
                "SteamVR overlay interface is unavailable.";

            disconnect();

            return false;
        }

        errorMessage.clear();

        return true;
    }

    void OpenVrSession::disconnect()
    {
        if (system_ != nullptr)
        {
            vr::VR_Shutdown();
        }

        system_ =
            nullptr;

        compositor_ =
            nullptr;

        settings_ =
            nullptr;

        applications_ =
            nullptr;
        
        overlay_ =
            nullptr;    
    }

    bool OpenVrSession::connected() const
    {
        return
            system_ != nullptr &&
            compositor_ != nullptr &&
            settings_ != nullptr;
    }

    vr::IVRSystem*
        OpenVrSession::system() const
    {
        return system_;
    }

    vr::IVRCompositor*
        OpenVrSession::compositor() const
    {
        return compositor_;
    }

    vr::IVRSettings*
        OpenVrSession::settings() const
    {
        return settings_;
    }

    vr::IVRApplications*
        OpenVrSession::applications() const
    {
        return applications_;
    }

    vr::IVROverlay*
        OpenVrSession::overlay() const
    {
        return overlay_;
    }
}
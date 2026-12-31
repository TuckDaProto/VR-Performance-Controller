#include <vrpc/OpenVrData.hpp>

#include <openvr.h>

namespace vrpc
{
    OpenVrData readOpenVrData()
    {
        OpenVrData result;

        vr::EVRInitError initializationError =
            vr::VRInitError_None;

        auto* vrSystem =
            vr::VR_Init(
                &initializationError,
                vr::VRApplication_Background);

        if (
            initializationError !=
                vr::VRInitError_None ||
            vrSystem == nullptr
        )
        {
            result.message =
                vr::VR_GetVRInitErrorAsEnglishDescription(
                    initializationError);

            return result;
        }

        result.connected =
            true;

        vrSystem->GetRecommendedRenderTargetSize(
            &result.recommendedWidth,
            &result.recommendedHeight);

        vr::ETrackedPropertyError propertyError =
            vr::TrackedProp_Success;

        result.refreshRateHz =
            vrSystem->GetFloatTrackedDeviceProperty(
                vr::k_unTrackedDeviceIndex_Hmd,
                vr::Prop_DisplayFrequency_Float,
                &propertyError);

        if (
            propertyError !=
                vr::TrackedProp_Success
        )
        {
            result.refreshRateHz =
                0.0;
        }

        result.message =
            "OpenVR connected.";

        vr::VR_Shutdown();

        return result;
    }
}
#include <vrpc/ControllerCommand.hpp>

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>

namespace
{
    vrpc::ControllerCommandKind parseKind(
        const std::string& command)
    {
        if (command == "set_scale")
        {
            return
                vrpc::ControllerCommandKind::SetScale;
        }

        if (command == "restore")
        {
            return
                vrpc::ControllerCommandKind::Restore;
        }

        if (command == "pause")
        {
            return
                vrpc::ControllerCommandKind::Pause;
        }

        if (command == "resume")
        {
            return
                vrpc::ControllerCommandKind::Resume;
        }

        if (command == "stop")
        {
            return
                vrpc::ControllerCommandKind::Stop;
        }

        if (command == "set_autolaunch")
        {
            return
                vrpc::ControllerCommandKind::
                    SetAutoLaunch;
        }

        if (command == "set_motion_smoothing")
        {
            return
                vrpc::ControllerCommandKind::
                    SetMotionSmoothing;
        }

        return
            vrpc::ControllerCommandKind::None;
    }
}

namespace vrpc
{
    ControllerCommand readControllerCommand(
        const std::filesystem::path& path,
        std::string& errorMessage)
    {
        ControllerCommand result;

        errorMessage.clear();

        std::error_code fileError;

        if (
            !std::filesystem::exists(
                path,
                fileError) ||
            fileError
        )
        {
            return result;
        }

        try
        {
            std::ifstream input(
                path);

            if (!input)
            {
                errorMessage =
                    "The controller command file could not be opened.";

                return result;
            }

            nlohmann::json document;

            input >>
                document;

            input.close();

            /*
                Consume the command only after it has been
                successfully parsed.
            */
            std::filesystem::remove(
                path,
                fileError);

            if (fileError)
            {
                errorMessage =
                    "The processed command file could not be removed.";

                return result;
            }

            const std::string commandName =
                document.value(
                    "command",
                    std::string {});

            result.kind =
                parseKind(
                    commandName);

            result.requestId =
                document.value(
                    "requestId",
                    std::string {});

            if (
                result.kind ==
                    ControllerCommandKind::SetScale
            )
            {
                if (
                    !document.contains(
                        "scalePercent") ||
                    !document[
                        "scalePercent"
                    ].is_number()
                )
                {
                    errorMessage =
                        "The set_scale command requires scalePercent.";

                    result.kind =
                        ControllerCommandKind::None;

                    return result;
                }

                const double percentage =
                    document[
                        "scalePercent"
                    ].get<double>();

                if (
                    !std::isfinite(
                        percentage) ||
                    percentage < 1.0 ||
                    percentage > 10000.0
                )
                {
                    errorMessage =
                        "The requested scale percentage is invalid.";

                    result.kind =
                        ControllerCommandKind::None;

                    return result;
                }

                result.scalePercent =
                    percentage;
            }

            // Commands that require an enabled/disabled value.
            if (
                result.kind ==
                    ControllerCommandKind::SetAutoLaunch ||
                result.kind ==
                    ControllerCommandKind::SetMotionSmoothing
            )
            {
                if (
                    !document.contains("enabled") ||
                    !document["enabled"].is_boolean()
                )
                {
                    errorMessage =
                        "This command requires a Boolean enabled value.";

                    result.kind =
                        ControllerCommandKind::None;

                    return result;
                }

                result.enabled =
                    document["enabled"].get<bool>();
            }
        }
        catch (
            const std::exception& exception)
        {
            errorMessage =
                std::string(
                    "Could not parse controller command: ") +
                exception.what();
        }

        return result;
    }
}
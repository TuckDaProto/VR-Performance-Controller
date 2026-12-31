#include <vrpc/GpuMemoryReader.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif

    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <Windows.h>
    #include <string>
#endif

#ifdef __linux__
    #include <dlfcn.h>
    #include <filesystem>
    #include <fstream>
    #include <optional>
    #include <string>
    #include <system_error>
#endif

namespace vrpc
{
    namespace
    {
        constexpr int NVML_SUCCESS = 0;

        constexpr double bytesPerGiB =
            1024.0 * 1024.0 * 1024.0;

        /*
            Minimal NVIDIA NVML declarations.

            These match the NVML C ABI and avoid
            requiring the NVIDIA SDK at build time.
        */

        struct nvmlDevice_st;

        using NvmlDevice =
            nvmlDevice_st*;

        using NvmlReturn =
            int;

        struct NvmlMemory
        {
            unsigned long long total = 0;
            unsigned long long free = 0;
            unsigned long long used = 0;
        };

        using NvmlInitFunction =
            NvmlReturn (*)();

        using NvmlShutdownFunction =
            NvmlReturn (*)();

        using NvmlGetCountFunction =
            NvmlReturn (*)(
                unsigned int*);

        using NvmlGetHandleFunction =
            NvmlReturn (*)(
                unsigned int,
                NvmlDevice*);

        using NvmlGetMemoryFunction =
            NvmlReturn (*)(
                NvmlDevice,
                NvmlMemory*);

#ifdef _WIN32

        using LibraryHandle =
            HMODULE;

        /*
            Load NVML from NVIDIA's standard
            Windows installation locations.

            Use absolute paths rather than relying
            on the DLL search path.
        */

        LibraryHandle loadNvmlLibrary()
        {
            wchar_t systemDirectory[MAX_PATH] = {};

            const UINT systemLength =
                GetSystemDirectoryW(
                    systemDirectory,
                    MAX_PATH);

            if (
                systemLength > 0 &&
                systemLength < MAX_PATH)
            {
                const std::wstring systemPath =
                    std::wstring(systemDirectory) +
                    L"\\nvml.dll";

                LibraryHandle library =
                    LoadLibraryW(
                        systemPath.c_str());

                if (library != nullptr)
                {
                    return library;
                }
            }

            /*
                Older NVIDIA driver installations
                may place NVML in the NVSMI directory.
            */

            wchar_t programFiles[MAX_PATH] = {};

            const DWORD programFilesLength =
                GetEnvironmentVariableW(
                    L"ProgramW6432",
                    programFiles,
                    MAX_PATH);

            if (
                programFilesLength > 0 &&
                programFilesLength < MAX_PATH)
            {
                const std::wstring nvmlPath =
                    std::wstring(programFiles) +
                    L"\\NVIDIA Corporation\\NVSMI\\nvml.dll";

                LibraryHandle library =
                    LoadLibraryW(
                        nvmlPath.c_str());

                if (library != nullptr)
                {
                    return library;
                }
            }

            return nullptr;
        }

        void* loadNvmlSymbol(
            LibraryHandle library,
            const char* symbol)
        {
            if (library == nullptr)
            {
                return nullptr;
            }

            return reinterpret_cast<void*>(
                GetProcAddress(
                    library,
                    symbol));
        }

        void closeNvmlLibrary(
            LibraryHandle library)
        {
            if (library != nullptr)
            {
                FreeLibrary(library);
            }
        }

#elif defined(__linux__)

        using LibraryHandle =
            void*;

        LibraryHandle loadNvmlLibrary()
        {
            return dlopen(
                "libnvidia-ml.so.1",
                RTLD_NOW | RTLD_LOCAL);
        }

        void* loadNvmlSymbol(
            LibraryHandle library,
            const char* symbol)
        {
            if (library == nullptr)
            {
                return nullptr;
            }

            return dlsym(
                library,
                symbol);
        }

        void closeNvmlLibrary(
            LibraryHandle library)
        {
            if (library != nullptr)
            {
                dlclose(library);
            }
        }

#else

        using LibraryHandle =
            void*;

        LibraryHandle loadNvmlLibrary()
        {
            return nullptr;
        }

        void* loadNvmlSymbol(
            LibraryHandle,
            const char*)
        {
            return nullptr;
        }

        void closeNvmlLibrary(
            LibraryHandle)
        {
        }

#endif

        #ifdef __linux__

        // ============================================================
        // AMDGPU sysfs VRAM monitoring
        // ============================================================

        std::optional<std::uint64_t> readSysfsUint64(
            const std::filesystem::path& path)
        {
            std::ifstream file(path);

            if (!file.is_open())
            {
                return std::nullopt;
            }

            std::uint64_t value = 0;

            if (!(file >> value))
            {
                return std::nullopt;
            }

            return value;
        }


        std::filesystem::path findAmdGpuDevice()
        {
            const std::filesystem::path drmDirectory =
                "/sys/class/drm";

            std::error_code error;

            if (!std::filesystem::exists(
                    drmDirectory,
                    error))
            {
                return {};
            }

            std::filesystem::path selectedDevice;

            std::uint64_t largestMemory = 0;

            std::filesystem::directory_iterator iterator(
                drmDirectory,
                std::filesystem::directory_options::
                    skip_permission_denied,
                error);

            const std::filesystem::directory_iterator end;

            while (!error && iterator != end)
            {
                const auto entry = *iterator;

                const auto name =
                    entry.path().filename().string();

                // Only inspect DRM card devices.
                if (
                    name.rfind("card", 0) == 0 &&
                    name.find('-') == std::string::npos)
                {
                    const auto devicePath =
                        entry.path() / "device";

                    const auto totalMemory =
                        readSysfsUint64(
                            devicePath /
                            "mem_info_vram_total");

                    const auto usedMemory =
                        readSysfsUint64(
                            devicePath /
                            "mem_info_vram_used");

                    if (
                        totalMemory.has_value() &&
                        usedMemory.has_value() &&
                        *totalMemory > largestMemory &&
                        *usedMemory <= *totalMemory)
                    {
                        largestMemory = *totalMemory;

                        selectedDevice = devicePath;
                    }
                }

                iterator.increment(error);
            }

            return selectedDevice;
        }


        GpuMemoryMetrics readAmdGpuMemory(
            const std::filesystem::path& devicePath)
        {
            GpuMemoryMetrics result;

            if (devicePath.empty())
            {
                return result;
            }

            const auto totalMemory =
                readSysfsUint64(
                    devicePath /
                    "mem_info_vram_total");

            const auto usedMemory =
                readSysfsUint64(
                    devicePath /
                    "mem_info_vram_used");

            if (
                !totalMemory.has_value() ||
                !usedMemory.has_value() ||
                *totalMemory == 0 ||
                *usedMemory > *totalMemory)
            {
                return result;
            }

            result.available = true;

            result.totalGiB =
                static_cast<double>(*totalMemory) /
                bytesPerGiB;

            result.usedGiB =
                static_cast<double>(*usedMemory) /
                bytesPerGiB;

            result.usedPercent =
                std::clamp(
                    static_cast<double>(*usedMemory) /
                        static_cast<double>(*totalMemory) *
                        100.0,
                    0.0,
                    100.0);

            return result;
        }

        #endif
    }

    struct GpuMemoryReader::Impl
    {
        LibraryHandle library = nullptr;

        NvmlInitFunction initialize = nullptr;

        #ifdef __linux__
            std::filesystem::path amdGpuDevicePath;
        #endif

        NvmlShutdownFunction shutdown = nullptr;

        NvmlGetCountFunction getDeviceCount = nullptr;

        NvmlGetHandleFunction getDeviceHandle = nullptr;

        NvmlGetMemoryFunction getMemoryInfo = nullptr;

        NvmlDevice selectedDevice = nullptr;

        bool initialized = false;

        bool deviceAvailable = false;

        Impl()
        {
        #ifdef __linux__

            // Discover AMDGPU memory monitoring.
            amdGpuDevicePath =
                findAmdGpuDevice();

        #endif

            /*
                Attempt to load NVIDIA NVML.
            */

            library =
                loadNvmlLibrary();

            if (library == nullptr)
            {
                return;
            }

            /*
                Resolve the required NVML functions.
            */

            initialize =
                reinterpret_cast<NvmlInitFunction>(
                    loadNvmlSymbol(
                        library,
                        "nvmlInit_v2"));

            shutdown =
                reinterpret_cast<NvmlShutdownFunction>(
                    loadNvmlSymbol(
                        library,
                        "nvmlShutdown"));

            getDeviceCount =
                reinterpret_cast<NvmlGetCountFunction>(
                    loadNvmlSymbol(
                        library,
                        "nvmlDeviceGetCount_v2"));

            getDeviceHandle =
                reinterpret_cast<NvmlGetHandleFunction>(
                    loadNvmlSymbol(
                        library,
                        "nvmlDeviceGetHandleByIndex_v2"));

            getMemoryInfo =
                reinterpret_cast<NvmlGetMemoryFunction>(
                    loadNvmlSymbol(
                        library,
                        "nvmlDeviceGetMemoryInfo"));

            /*
                All required functions must exist.
            */

            if (
                initialize == nullptr ||
                shutdown == nullptr ||
                getDeviceCount == nullptr ||
                getDeviceHandle == nullptr ||
                getMemoryInfo == nullptr)
            {
                return;
            }

            /*
                Initialize NVIDIA Management Library.
            */

            if (
                initialize() != NVML_SUCCESS)
            {
                return;
            }

            initialized = true;

            /*
                Enumerate NVIDIA GPUs.
            */

            unsigned int deviceCount = 0;

            if (
                getDeviceCount(
                    &deviceCount) != NVML_SUCCESS ||
                deviceCount == 0)
            {
                return;
            }

            /*
                Select the NVIDIA GPU with the
                largest dedicated VRAM capacity.

                This preserves the original Linux
                implementation's selection behavior.
            */

            unsigned long long largestMemory = 0;

            for (
                unsigned int index = 0;
                index < deviceCount;
                ++index)
            {
                NvmlDevice candidate = nullptr;

                if (
                    getDeviceHandle(
                        index,
                        &candidate) != NVML_SUCCESS ||
                    candidate == nullptr)
                {
                    continue;
                }

                NvmlMemory memory {};

                if (
                    getMemoryInfo(
                        candidate,
                        &memory) != NVML_SUCCESS)
                {
                    continue;
                }

                if (
                    memory.total > largestMemory)
                {
                    largestMemory = memory.total;

                    selectedDevice = candidate;

                    deviceAvailable = true;
                }
            }
        }

        ~Impl()
        {
            /*
                Shut down NVML before unloading
                the shared library.
            */

            if (
                initialized &&
                shutdown != nullptr)
            {
                shutdown();
            }

            closeNvmlLibrary(library);

            library = nullptr;
        }

        GpuMemoryMetrics read()
        {
            GpuMemoryMetrics result;

            // Prefer NVIDIA NVML when available.
            if (
                initialized &&
                deviceAvailable &&
                selectedDevice != nullptr &&
                getMemoryInfo != nullptr)
            {
                NvmlMemory memory {};

                if (
                    getMemoryInfo(
                        selectedDevice,
                        &memory) == NVML_SUCCESS &&
                    memory.total > 0)
                {
                    result.available = true;

                    result.totalGiB =
                        static_cast<double>(memory.total) /
                        bytesPerGiB;

                    result.usedGiB =
                        static_cast<double>(memory.used) /
                        bytesPerGiB;

                    result.usedPercent =
                        std::clamp(
                            static_cast<double>(memory.used) /
                                static_cast<double>(memory.total) *
                                100.0,
                            0.0,
                            100.0);

                    return result;
                }
            }

        #ifdef __linux__

            // Fall back to AMDGPU sysfs monitoring.
            if (!amdGpuDevicePath.empty())
            {
                return readAmdGpuMemory(
                    amdGpuDevicePath);
            }

        #endif

            return result;
        }
    };

    GpuMemoryReader::GpuMemoryReader()
        : impl_(std::make_unique<Impl>())
    {
    }

    GpuMemoryReader::~GpuMemoryReader() =
        default;

    GpuMemoryMetrics GpuMemoryReader::read()
    {
        return impl_->read();
    }

    bool GpuMemoryReader::available() const
    {
    #ifdef __linux__

        return
            impl_->deviceAvailable ||
            !impl_->amdGpuDevicePath.empty();

    #else

        return impl_->deviceAvailable;

    #endif
    }
}
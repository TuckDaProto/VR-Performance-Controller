#pragma once

#include <memory>

namespace vrpc
{
    struct GpuMemoryMetrics
    {
        bool available =
            false;

        double usedGiB =
            0.0;

        double totalGiB =
            0.0;

        double usedPercent =
            0.0;
    };

    class GpuMemoryReader
    {
    public:
        GpuMemoryReader();

        ~GpuMemoryReader();

        GpuMemoryReader(
            const GpuMemoryReader&) =
                delete;

        GpuMemoryReader& operator=(
            const GpuMemoryReader&) =
                delete;

        [[nodiscard]]
        GpuMemoryMetrics read();

        [[nodiscard]]
        bool available() const;

    private:
        struct Impl;

        std::unique_ptr<Impl> impl_;
    };
}
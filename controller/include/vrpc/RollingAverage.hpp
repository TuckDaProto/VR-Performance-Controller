#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace vrpc
{
    class RollingAverage
    {
    public:
        explicit RollingAverage(
            std::size_t capacity)
            : values_(
                capacity,
                0.0),
              capacity_(
                capacity)
        {
        }

        void add(
            double value)
        {
            if (
                capacity_ == 0 ||
                !std::isfinite(value)
            )
            {
                return;
            }

            if (count_ < capacity_)
            {
                values_[nextIndex_] =
                    value;

                sum_ +=
                    value;

                ++count_;
            }
            else
            {
                sum_ -=
                    values_[nextIndex_];

                values_[nextIndex_] =
                    value;

                sum_ +=
                    value;
            }

            nextIndex_ =
                (nextIndex_ + 1) %
                capacity_;
        }

        [[nodiscard]]
        double average() const
        {
            return
                count_ > 0
                    ? sum_ /
                        static_cast<double>(
                            count_)
                    : 0.0;
        }

        [[nodiscard]]
        std::size_t count() const
        {
            return count_;
        }

        void clear()
        {
            std::fill(
                values_.begin(),
                values_.end(),
                0.0);

            count_ =
                0;

            nextIndex_ =
                0;

            sum_ =
                0.0;
        }

    private:
        std::vector<double> values_;

        std::size_t capacity_ =
            0;

        std::size_t count_ =
            0;

        std::size_t nextIndex_ =
            0;

        double sum_ =
            0.0;
    };
}
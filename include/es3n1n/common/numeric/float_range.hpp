#pragma once
#include <cstdint>
#include <limits>

namespace numeric {
    /// \brief A floating point range representation (from 0.F to 1.F)
    struct FloatRange {
        /* implicit */ constexpr FloatRange(const float value): value(value) { } // NOLINT(google-explicit-constructor, hicpp-explicit-conversions)
        explicit constexpr FloatRange(uint8_t) = delete;

        /* implicit */ constexpr operator float() const { // NOLINT(hicpp-explicit-conversions)
            return value;
        }

        float value = 0.F;
    };

    /// Backporting for older version of common lib
    using flt_range_t = FloatRange;
} // namespace numeric

template <>
class std::numeric_limits<numeric::flt_range_t> : public std::numeric_limits<float> {
public:
    [[nodiscard]] static constexpr numeric::flt_range_t(min)() noexcept {
        return 0.F;
    }

    [[nodiscard]] static constexpr numeric::flt_range_t(max)() noexcept {
        return 1.F;
    }
};

#pragma once
#include <bit>
#include <concepts>
#include <utility>

namespace numeric {
    template <std::integral Ty>
    [[nodiscard]] constexpr Ty to_le(const Ty value) noexcept {
        if constexpr (std::endian::native == std::endian::big) {
            return std::byteswap(value);
        } else {
            return value;
        }
    }

    template <std::integral Ty>
    [[nodiscard]] constexpr Ty to_be(const Ty value) noexcept {
        if constexpr (std::endian::native == std::endian::little) {
            return std::byteswap(value);
        } else {
            return value;
        }
    }

    template <std::integral Ty>
    [[nodiscard]] constexpr Ty to_endian(const Ty value, const std::endian endian) noexcept {
        switch (endian) {
        case std::endian::big:
            return to_be(value);
        case std::endian::little:
            return to_le(value);
        }
        std::unreachable();
    }
} // namespace numeric

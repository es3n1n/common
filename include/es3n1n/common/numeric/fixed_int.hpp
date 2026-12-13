#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "es3n1n/common/options.hpp"

namespace numeric {
    /// \brief A signed two's complement fixed-width integer with wrapping arithmetic
    /// \tparam Bits The number of bits, including the sign bit
    template <std::size_t Bits>
        requires(Bits > 0)
    class FixedInt {
#if defined(COMMON_HAS_NATIVE_INT128)
        using WordTy = std::conditional_t<(Bits > 32), std::uint64_t, std::uint32_t>;
        using WideTy = std::conditional_t<(Bits > 32), __uint128_t, std::uint64_t>;
        using SignedWideTy = std::conditional_t<(Bits > 32), __int128_t, std::int64_t>;
#else
        using WordTy = std::uint32_t;
        using WideTy = std::uint64_t;
        using SignedWideTy = std::int64_t;
#endif

        static constexpr std::size_t kWordBits = std::numeric_limits<WordTy>::digits;
        static constexpr std::size_t kWordCount = ((Bits - 1) / kWordBits) + 1;
        static constexpr WordTy kSignBit = WordTy{1} << ((Bits - 1) % kWordBits);
        static constexpr WordTy kTopMask = kSignBit | (kSignBit - 1);
        static constexpr std::size_t kHalfWordBits = kWordBits / 2;
        static constexpr WordTy kHalfWordMask = (std::numeric_limits<std::uint32_t>::max)();

    public:
        static constexpr std::size_t bits = Bits;

        constexpr FixedInt() = default;

        // NOLINTBEGIN(google-explicit-constructor, hicpp-explicit-conversions)
        template <std::integral Ty>
        constexpr /* implicit */ FixedInt(const Ty value) noexcept {
            using PromotedTy = std::common_type_t<Ty, SignedWideTy>;
            auto remaining = static_cast<PromotedTy>(value);
            for (auto& word : words_) {
                word = static_cast<WordTy>(remaining);
                remaining >>= kWordBits; // NOLINT(hicpp-signed-bitwise)
            }
            words_.back() &= kTopMask;
        }
        // NOLINTEND(google-explicit-constructor, hicpp-explicit-conversions)

        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return *this != FixedInt{};
        }

        template <std::integral Ty>
            requires(!std::same_as<Ty, bool>)
        [[nodiscard]] constexpr explicit operator Ty() const noexcept {
            using UnsignedTy = std::make_unsigned_t<Ty>;
            UnsignedTy value = 0;
            const auto fill = sign_fill();
            for (std::size_t i = 0; i * kWordBits < std::numeric_limits<UnsignedTy>::digits; ++i) {
                value |= static_cast<UnsignedTy>(extended_word(i, fill)) << (i * kWordBits);
            }
            return static_cast<Ty>(value);
        }

        constexpr FixedInt& operator++() noexcept {
            return *this += 1;
        }

        constexpr FixedInt& operator--() noexcept {
            return *this -= 1;
        }

        constexpr FixedInt operator++(int) noexcept {
            auto tmp = *this;
            ++*this;
            return tmp;
        }

        constexpr FixedInt operator--(int) noexcept {
            auto tmp = *this;
            --*this;
            return tmp;
        }

        constexpr FixedInt& operator+=(const FixedInt& rhs) noexcept {
            WideTy carry = 0;
            for (std::size_t i = 0; i < kWordCount; ++i) {
                const auto sum = carry + words_[i] + rhs.words_[i];
                words_[i] = static_cast<WordTy>(sum);
                carry = sum >> kWordBits;
            }
            words_.back() &= kTopMask;
            return *this;
        }

        constexpr FixedInt& operator-=(const FixedInt& rhs) noexcept {
            WideTy borrow = 0;
            for (std::size_t i = 0; i < kWordCount; ++i) {
                const auto subtrahend = borrow + rhs.words_[i];
                borrow = words_[i] < subtrahend;
                words_[i] = static_cast<WordTy>(words_[i] - subtrahend);
            }
            words_.back() &= kTopMask;
            return *this;
        }

        constexpr FixedInt& operator*=(const FixedInt& rhs) noexcept {
            return *this = *this * rhs;
        }

        constexpr FixedInt& operator/=(const FixedInt& rhs) {
            return *this = *this / rhs;
        }

        constexpr FixedInt& operator%=(const FixedInt& rhs) {
            return *this = *this % rhs;
        }

        constexpr FixedInt& operator&=(const FixedInt& rhs) noexcept {
            for (std::size_t i = 0; i < kWordCount; ++i) {
                words_[i] &= rhs.words_[i];
            }
            return *this;
        }

        constexpr FixedInt& operator|=(const FixedInt& rhs) noexcept {
            for (std::size_t i = 0; i < kWordCount; ++i) {
                words_[i] |= rhs.words_[i];
            }
            return *this;
        }

        constexpr FixedInt& operator^=(const FixedInt& rhs) noexcept {
            for (std::size_t i = 0; i < kWordCount; ++i) {
                words_[i] ^= rhs.words_[i];
            }
            return *this;
        }

        constexpr FixedInt& operator<<=(const std::size_t shift) noexcept {
            if (shift >= Bits) {
                return *this = {};
            }

            const auto offset = shift / kWordBits;
            const auto count = shift % kWordBits;
            for (std::size_t i = kWordCount; i-- > offset;) {
                const auto src = i - offset;
                words_[i] = words_[src] << count;
                if (count != 0 && src != 0) {
                    words_[i] |= words_[src - 1] >> (kWordBits - count);
                }
            }

            std::fill_n(words_.begin(), offset, 0);
            words_.back() &= kTopMask;
            return *this;
        }

        constexpr FixedInt& operator>>=(const std::size_t shift) noexcept {
            shift_right(shift, sign_fill());
            return *this;
        }

        [[nodiscard]] constexpr bool operator==(const FixedInt&) const noexcept = default;

        [[nodiscard]] constexpr std::strong_ordering operator<=>(const FixedInt& rhs) const noexcept {
            if (is_negative() != rhs.is_negative()) {
                return is_negative() ? std::strong_ordering::less : std::strong_ordering::greater;
            }
            return compare_unsigned(rhs);
        }

        [[nodiscard]] constexpr FixedInt operator+() const noexcept {
            return *this;
        }

        [[nodiscard]] constexpr FixedInt operator-() const noexcept {
            return FixedInt{} - *this;
        }

        [[nodiscard]] constexpr FixedInt operator~() const noexcept {
            FixedInt result;
            for (std::size_t i = 0; i < kWordCount; ++i) {
                result.words_[i] = ~words_[i];
            }
            result.words_.back() &= kTopMask;
            return result;
        }

        [[nodiscard]] friend constexpr FixedInt operator+(FixedInt lhs, const FixedInt& rhs) noexcept {
            lhs += rhs;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator-(FixedInt lhs, const FixedInt& rhs) noexcept {
            lhs -= rhs;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator*(const FixedInt& lhs, const FixedInt& rhs) noexcept {
            if constexpr (kWordCount == 2) {
                return from_double_word(lhs.double_word() * rhs.double_word());
            }

            FixedInt result;
            for (std::size_t i = 0; i < kWordCount; ++i) {
                WideTy carry = 0;
                for (std::size_t j = 0; j < kWordCount - i; ++j) {
                    const auto product = (static_cast<WideTy>(lhs.words_[i]) * rhs.words_[j]) + result.words_[i + j] + carry;
                    result.words_[i + j] = static_cast<WordTy>(product);
                    carry = product >> kWordBits;
                }
            }
            result.words_.back() &= kTopMask;
            return result;
        }

        [[nodiscard]] friend constexpr FixedInt operator/(const FixedInt& lhs, const FixedInt& rhs) {
            return div_mod(lhs, rhs).first;
        }

        [[nodiscard]] friend constexpr FixedInt operator%(const FixedInt& lhs, const FixedInt& rhs) {
            return div_mod(lhs, rhs).second;
        }

        [[nodiscard]] friend constexpr FixedInt operator&(FixedInt lhs, const FixedInt& rhs) noexcept {
            lhs &= rhs;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator|(FixedInt lhs, const FixedInt& rhs) noexcept {
            lhs |= rhs;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator^(FixedInt lhs, const FixedInt& rhs) noexcept {
            lhs ^= rhs;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator<<(FixedInt lhs, const std::size_t shift) noexcept {
            lhs <<= shift;
            return lhs;
        }

        [[nodiscard]] friend constexpr FixedInt operator>>(FixedInt lhs, const std::size_t shift) noexcept {
            lhs >>= shift;
            return lhs;
        }

    private:
        [[nodiscard]] constexpr bool is_negative() const noexcept {
            return (words_.back() & kSignBit) != 0;
        }

        [[nodiscard]] constexpr WordTy sign_fill() const noexcept {
            return is_negative() ? ~WordTy{0} : 0;
        }

        [[nodiscard]] constexpr WordTy extended_word(const std::size_t index, const WordTy fill) const noexcept {
            if (index >= kWordCount) {
                return fill;
            }
            return index == kWordCount - 1 ? words_[index] | (fill & ~kTopMask) : words_[index];
        }

        constexpr void shift_right(const std::size_t shift, const WordTy fill) noexcept {
            const auto offset = shift / kWordBits;
            const auto count = shift % kWordBits;
            for (std::size_t i = 0; i < kWordCount; ++i) {
                const auto src = i + offset;
                const auto pair = (static_cast<WideTy>(extended_word(src + 1, fill)) << kWordBits) | extended_word(src, fill);
                words_[i] = static_cast<WordTy>(pair >> count);
            }
            words_.back() &= kTopMask;
        }

        [[nodiscard]] constexpr std::strong_ordering compare_unsigned(const FixedInt& rhs) const noexcept {
            for (std::size_t i = kWordCount; i-- > 0;) {
                if (words_[i] != rhs.words_[i]) {
                    return words_[i] <=> rhs.words_[i];
                }
            }
            return std::strong_ordering::equal;
        }

        [[nodiscard]] constexpr std::size_t bit_width() const noexcept {
            for (std::size_t i = kWordCount; i-- > 0;) {
                if (words_[i] != 0) {
                    return (i * kWordBits) + static_cast<std::size_t>(std::bit_width(words_[i]));
                }
            }
            return 0;
        }

        [[nodiscard]] constexpr WideTy double_word() const noexcept
            requires(kWordCount == 2)
        {
            return (static_cast<WideTy>(words_[1]) << kWordBits) | words_[0];
        }

        [[nodiscard]] static constexpr FixedInt from_double_word(const WideTy value) noexcept
            requires(kWordCount == 2)
        {
            FixedInt result;
            result.words_[0] = static_cast<WordTy>(value);
            result.words_[1] = static_cast<WordTy>(value >> kWordBits) & kTopMask;
            return result;
        }

        [[nodiscard]] static constexpr WordTy quotient_digit(const WideTy partial, const WordTy divisor) noexcept
            requires(kWordBits == 64)
        {
            const auto top = static_cast<WordTy>(partial >> kHalfWordBits);
            const auto estimate = top / (divisor >> kHalfWordBits);
            const auto rest = ((top % (divisor >> kHalfWordBits)) << kHalfWordBits) | (static_cast<WordTy>(partial) & kHalfWordMask);
            const auto product = estimate * (divisor & kHalfWordMask);
            const auto correction = product - rest > divisor ? 2U : 1U;
            return product > rest ? estimate - correction : estimate;
        }

        [[nodiscard]] static constexpr std::pair<WideTy, WideTy> divide_positive(const WideTy lhs, const WideTy rhs) noexcept
            requires(kWordBits == 64)
        {
            const auto high = static_cast<WordTy>(lhs >> kWordBits);
            const auto low = static_cast<WordTy>(lhs);
            const auto divisor_high = static_cast<WordTy>(rhs >> kWordBits);
            const auto divisor_low = static_cast<WordTy>(rhs);
            if ((high | divisor_high) == 0) {
                return {low / divisor_low, low % divisor_low};
            }

            if (divisor_high > kHalfWordMask) {
                const auto estimate = high / divisor_high;
                const auto product = estimate * rhs;
                const bool overshoot = product > lhs;
                return {estimate - overshoot, lhs - product + (overshoot ? rhs : 0)};
            }

            if (rhs <= kHalfWordMask) {
                const auto middle = ((high % divisor_low) << kHalfWordBits) | (low >> kHalfWordBits);
                const auto last = ((middle % divisor_low) << kHalfWordBits) | (low & kHalfWordMask);
                const auto quotient =
                    (static_cast<WideTy>(high / divisor_low) << kWordBits) | ((middle / divisor_low) << kHalfWordBits) | (last / divisor_low);
                return {quotient, last % divisor_low};
            }

            if (divisor_high == 0 && high < divisor_low) {
                const auto shift = static_cast<unsigned>(std::countl_zero(divisor_low));
                const auto divisor = divisor_low << shift;
                const auto dividend = shift == 0 ? lhs : lhs << shift;
                const auto upper = quotient_digit(dividend >> kHalfWordBits, divisor);
                const auto rem = static_cast<WordTy>(dividend >> kHalfWordBits) - (upper * divisor);
                const auto rest = (static_cast<WideTy>(rem) << kHalfWordBits) | (static_cast<WordTy>(dividend) & kHalfWordMask);
                const auto lower = quotient_digit(rest, divisor);
                const auto remainder = static_cast<WordTy>(rest) - (lower * divisor);
                return {(upper << kHalfWordBits) | lower, remainder >> shift};
            }

            return {lhs / rhs, lhs % rhs};
        }

        [[nodiscard]] static constexpr std::pair<FixedInt, FixedInt> div_mod(FixedInt dividend, FixedInt divisor) {
            if (!divisor) [[unlikely]] {
                throw std::domain_error("Division by zero");
            }

            if constexpr (kWordCount == 2 && kWordBits == 64) {
                if (!dividend.is_negative() && !divisor.is_negative()) {
                    const auto [q, r] = divide_positive(dividend.double_word(), divisor.double_word());
                    return {from_double_word(q), from_double_word(r)};
                }
            }

            const bool negate_remainder = dividend.is_negative();
            const bool negate_quotient = negate_remainder != divisor.is_negative();
            if (negate_remainder) {
                dividend = -dividend;
            }
            if (divisor.is_negative()) {
                divisor = -divisor;
            }

            FixedInt quotient;
            if constexpr (kWordCount == 1) {
                quotient.words_[0] = dividend.words_[0] / divisor.words_[0];
                dividend.words_[0] %= divisor.words_[0];
            } else if constexpr (kWordCount == 2) {
                const auto lhs = dividend.double_word();
                const auto rhs = divisor.double_word();
                quotient = from_double_word(lhs / rhs);
                dividend = from_double_word(lhs % rhs);
            } else if (const auto divisor_bits = divisor.bit_width(); divisor_bits <= kWordBits) {
                WideTy remainder = 0;
                for (std::size_t i = kWordCount; i-- > 0;) {
                    const auto partial = (remainder << kWordBits) | dividend.words_[i];
                    quotient.words_[i] = static_cast<WordTy>(partial / divisor.words_[0]);
                    remainder = partial % divisor.words_[0];
                }
                dividend = static_cast<WordTy>(remainder);
            } else if (dividend.compare_unsigned(divisor) >= 0) {
                const auto shift = dividend.bit_width() - divisor_bits;
                divisor <<= shift;
                for (std::size_t i = shift + 1; i-- > 0;) {
                    if (dividend.compare_unsigned(divisor) >= 0) {
                        dividend -= divisor;
                        quotient.words_[i / kWordBits] |= WordTy{1} << (i % kWordBits);
                    }
                    divisor.shift_right(1, 0);
                }
            }

            return {negate_quotient ? -quotient : quotient, negate_remainder ? -dividend : dividend};
        }

        alignas(kWordCount == 2 ? alignof(WideTy) : alignof(WordTy)) std::array<WordTy, kWordCount> words_ = {};
    };

    using Int128 = FixedInt<128>;
    using Int256 = FixedInt<256>;
    using Int512 = FixedInt<512>;
} // namespace numeric

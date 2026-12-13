#include "es3n1n/common/numeric/fixed_int.hpp"
#include <gtest/gtest.h>

using numeric::Int128;
using numeric::Int256;

constexpr auto kMaxU32 = (std::numeric_limits<std::uint32_t>::max)();
constexpr auto kMaxU64 = (std::numeric_limits<std::uint64_t>::max)();

namespace {
    constexpr Int256 make_int256(const std::uint64_t w3, const std::uint64_t w2, const std::uint64_t w1, const std::uint64_t w0) {
        return (Int256{w3} << 192) | (Int256{w2} << 128) | (Int256{w1} << 64) | w0;
    }
} // namespace

static_assert(sizeof(Int128) == 16);
static_assert(sizeof(Int256) == 32);
static_assert(sizeof(numeric::Int512) == 64);
static_assert((Int128{1} << 100) / (Int128{1} << 36) == (Int128{1} << 64));
static_assert((Int256{1} << 200) / ((Int256{1} << 136) + 1) == (Int256{1} << 64) - 1);
static_assert(static_cast<int>(numeric::FixedInt<5>{17}) == -15);

TEST(fixed_int, conversions) {
    const Int128 high = Int128{1} << 96;

    EXPECT_FALSE(Int128{});
    EXPECT_TRUE(high);
    EXPECT_GT(Int128{kMaxU64}, 0);
    EXPECT_EQ(static_cast<std::uint64_t>(high | kMaxU64), kMaxU64);
    EXPECT_EQ(static_cast<std::int64_t>(Int128{-42}), -42);
    EXPECT_EQ(static_cast<std::uint64_t>(numeric::FixedInt<9>{-1}), kMaxU64);
}

TEST(fixed_int, carry_and_borrow) {
    const auto high = Int128{1} << 64;
    Int128 value = kMaxU64;

    EXPECT_EQ(value++, kMaxU64);
    EXPECT_EQ(value, high);
    EXPECT_EQ(--value, kMaxU64);
    EXPECT_EQ(value + value, (high << 1) - 2);
    EXPECT_EQ(0 - high, -high);
    EXPECT_LT(-high, -1);
    EXPECT_LT(kMaxU64, high);
}

TEST(fixed_int, signed_limits) {
    const auto min = Int128{1} << 127;
    const auto max = ~min;

    EXPECT_LT(min, 0);
    EXPECT_GT(max, 0);
    EXPECT_EQ(max + 1, min);
    EXPECT_EQ(min - 1, max);
    EXPECT_EQ(-min, min);
    EXPECT_EQ(min / -1, min);
    EXPECT_EQ(min % -1, 0);
    EXPECT_EQ(min / min, 1);
    EXPECT_EQ(max % min, max);
}

TEST(fixed_int, multiplication) {
    Int128 value = kMaxU64;
    value *= value;

    EXPECT_EQ(value, 1 - (Int128{1} << 65));
    EXPECT_EQ((Int128{1} << 79) * (Int128{1} << 49), 0);
    EXPECT_EQ(-3 * (Int128{1} << 83), -(Int128{3} << 83));
}

TEST(fixed_int, division_and_remainder) {
    const auto divisor = (Int128{1} << 70) + 3;
    const auto quotient = (Int128{1} << 46) + 5;
    const auto dividend = divisor * quotient + 7;

    EXPECT_EQ(dividend / divisor, quotient);
    EXPECT_EQ(dividend / -divisor, -quotient);
    EXPECT_EQ(-dividend / divisor, -quotient);
    EXPECT_EQ(-dividend / -divisor, quotient);
    EXPECT_EQ(-dividend % divisor, -7);
    EXPECT_EQ(dividend % -divisor, 7);
    EXPECT_THROW(static_cast<void>(dividend / 0), std::domain_error);
    EXPECT_THROW(static_cast<void>(dividend % 0), std::domain_error);
}

TEST(fixed_int, division_boundaries) {
    const auto base = Int128{1} << 32;
    const auto cube = Int128{1} << 96;

    EXPECT_EQ(Int128{kMaxU64} / kMaxU32, base + 1);
    EXPECT_EQ((cube - 1) / kMaxU32, base * base + base + 1);
    EXPECT_EQ((cube - 1) % kMaxU32, 0);

    const auto divisor = base + 1;
    const auto dividend = (divisor << 64) - 1;
    EXPECT_EQ(dividend / divisor, kMaxU64);
    EXPECT_EQ(dividend % divisor, divisor - 1);
    EXPECT_EQ((dividend + 1) / divisor, Int128{1} << 64);

    const auto normalized = (Int128{1} << 63) + kMaxU32;
    const auto partial = (normalized - 1) << 32;
    EXPECT_EQ(partial / normalized, base - 1);
    EXPECT_EQ(partial % normalized, normalized - base);

    const auto large = cube + 1;
    EXPECT_EQ((large * 7 - 1) / large, 6);
    EXPECT_EQ((large * 7 - 1) % large, cube);
    EXPECT_EQ((large * 7) / large, 7);
    EXPECT_EQ((large * 7) % large, 0);
}

TEST(fixed_int, wide_division) {
    using Int257 = numeric::FixedInt<257>;
    const auto quotient = (Int257{1} << 152) + (Int257{1} << 63) + 1;

    for (const auto divisor : {Int257{kMaxU32}, Int257{kMaxU64}, (Int257{1} << 95) + 7}) {
        const auto dividend = quotient * divisor + 42;
        EXPECT_EQ(dividend / divisor, quotient);
        EXPECT_EQ(-dividend % divisor, -42);
    }
}

TEST(fixed_int, bitwise_and_shifts) {
    const auto high = Int128{1} << 95;
    auto value = high | 3;

    EXPECT_EQ(value & ~high, 3);
    EXPECT_EQ(value ^ 3, high);
    EXPECT_EQ(value >> 0, value);
    EXPECT_EQ(value >> 63, Int128{1} << 32);
    EXPECT_EQ(-high >> 96, -1);
    EXPECT_EQ(value << 128, 0);
    EXPECT_EQ(value >> 128, 0);
    EXPECT_EQ(-value >> 129, -1);

    value <<= 32;
    EXPECT_EQ(value >> 32, -high + 3);
}

TEST(fixed_int, partial_word) {
    using Int65 = numeric::FixedInt<65>;
    const Int65 max = kMaxU64;
    const auto min = max + 1;

    EXPECT_EQ(min, ~max);
    EXPECT_EQ(min << 1, 0);
    EXPECT_EQ(min >> 63, -2);
    EXPECT_EQ(min / 2, -(Int65{1} << 63));
    EXPECT_EQ(max * max, 1);
    EXPECT_EQ(numeric::FixedInt<1>{1} + 1, 0);
    EXPECT_EQ((numeric::FixedInt<257>{1} << 192) >> 190, 4);
}

TEST(fixed_int, int256_add_sub) {
    const auto min = Int256{1} << 255;
    const auto max = ~min;

    EXPECT_EQ((Int256{1} << 192) - 1, make_int256(0, kMaxU64, kMaxU64, kMaxU64));
    EXPECT_EQ(((Int256{1} << 192) - 1) + 1, Int256{1} << 192);
    EXPECT_EQ(Int256{-2}, make_int256(kMaxU64, kMaxU64, kMaxU64, kMaxU64 - 1));
    EXPECT_EQ(max + 1, min);
    EXPECT_EQ(min - 1, max);
    EXPECT_EQ(-min, min);

    EXPECT_LT(min, -(Int256{1} << 254));
    EXPECT_LT(-(Int256{1} << 200), -(Int256{1} << 199));
    EXPECT_LT(make_int256(1, 0, 0, 0), make_int256(1, 0, 0, 1));
    EXPECT_EQ(static_cast<std::uint64_t>(make_int256(1, 2, 3, 4)), 4);
    EXPECT_EQ(static_cast<std::int64_t>(Int256{-42}), -42);
}

TEST(fixed_int, int256_multiplication) {
    const auto x = make_int256(0x0123456789abcdef, 0xfedcba9876543210, 0x0f1e2d3c4b5a6978, 0x8796a5b4c3d2e1f0);
    const auto y = make_int256(0, 0, 0x1122334455667788, 0x99aabbccddeeff00);
    const auto low = (Int256{1} << 128) - 1;

    EXPECT_EQ(x * y, make_int256(0x52c7a19c73e3a78f, 0xbd43666a94276878, 0x6755422e1902ebd3, 0xbaa085694c2e1000));
    EXPECT_EQ(-x * y, make_int256(0xad385e638c1c5870, 0x42bc99956bd89787, 0x98aabdd1e6fd142c, 0x455f7a96b3d1f000));
    EXPECT_EQ(low * low, 1 - (Int256{1} << 129));
    EXPECT_EQ(((Int256{1} << 64) + 1) * ((Int256{1} << 64) - 1), low);
    EXPECT_EQ((Int256{1} << 200) * (Int256{1} << 100), 0);
    EXPECT_EQ(-3 * (Int256{1} << 200), -(Int256{3} << 200));
    EXPECT_EQ(-1 * (Int256{1} << 255), Int256{1} << 255);
}

TEST(fixed_int, int256_division) {
    const auto min = Int256{1} << 255;
    const auto max = ~min;

    const auto quotient = (Int256{1} << 190) + (Int256{1} << 64) + 3;
    for (const auto divisor : {Int256{kMaxU32}, Int256{kMaxU64}}) {
        const auto dividend = quotient * divisor + 12345;
        EXPECT_EQ(dividend / divisor, quotient);
        EXPECT_EQ(dividend % divisor, 12345);
        EXPECT_EQ(-dividend / divisor, -quotient);
        EXPECT_EQ(-dividend % divisor, -12345);
    }

    const auto divisor = (Int256{1} << 130) + 12345;
    const auto wide_quotient = (Int256{1} << 100) + 7;
    const auto remainder = (Int256{1} << 129) + 99;
    const auto dividend = wide_quotient * divisor + remainder;
    EXPECT_EQ(dividend / divisor, wide_quotient);
    EXPECT_EQ(dividend % divisor, remainder);
    EXPECT_EQ(dividend / -divisor, -wide_quotient);
    EXPECT_EQ(dividend % -divisor, remainder);
    EXPECT_EQ(-dividend / divisor, -wide_quotient);
    EXPECT_EQ(-dividend % -divisor, -remainder);
    EXPECT_EQ(remainder / divisor, 0);
    EXPECT_EQ(remainder % divisor, remainder);

    EXPECT_EQ(max / (Int256{1} << 64), max >> 64);
    EXPECT_EQ(max % (Int256{1} << 64), kMaxU64);

    EXPECT_EQ(min / -1, min);
    EXPECT_EQ(min % -1, 0);
    EXPECT_EQ(min / min, 1);
    EXPECT_EQ(max % min, max);
    EXPECT_THROW(static_cast<void>(max / 0), std::domain_error);
}

TEST(fixed_int, int256_shifts) {
    const auto x = make_int256(0x0123456789abcdef, 0xfedcba9876543210, 0x0f1e2d3c4b5a6978, 0x8796a5b4c3d2e1f0);
    const auto min = Int256{1} << 255;

    EXPECT_EQ(x << 0, x);
    EXPECT_EQ(x << 64, make_int256(0xfedcba9876543210, 0x0f1e2d3c4b5a6978, 0x8796a5b4c3d2e1f0, 0));
    EXPECT_EQ(x << 65, make_int256(0xfdb97530eca86420, 0x1e3c5a7896b4d2f1, 0x0f2d4b6987a5c3e0, 0));
    EXPECT_EQ(x >> 65, make_int256(0, 0x0091a2b3c4d5e6f7, 0xff6e5d4c3b2a1908, 0x078f169e25ad34bc));
    EXPECT_EQ(-x >> 100, make_int256(kMaxU64, 0xffffffffffedcba9, 0x8765432100123456, 0x789abcdeff0e1d2c));
    EXPECT_EQ(x << 256, 0);
    EXPECT_EQ(x >> 256, 0);

    EXPECT_EQ(min >> 64, -(Int256{1} << 191));
    EXPECT_EQ(min >> 255, -1);
    EXPECT_EQ(min >> 300, -1);
    EXPECT_EQ(Int256{-1} << 255, min);
}

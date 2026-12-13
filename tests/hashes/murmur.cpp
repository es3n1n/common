#include "es3n1n/common/hashes/murmur.hpp"
#include <gtest/gtest.h>

namespace {
    constexpr numeric::Int128 digest(const std::uint64_t low, const std::uint64_t high) {
        return (numeric::Int128{high} << 64) | low;
    }
} // namespace

/// Ensure compile-time hashing works
static_assert("hello"_murmur3_32 == 0x248bfa47);
static_assert("\xff"_murmur3_32 == 0xfd6cf10d);
static_assert("hello"_murmur3_128 == digest(0xcbd8a7b341bd9b02, 0x5b1e906a48ae1d19));
static_assert("a\0b"_murmur3_128 == digest(0x2def92d2c1e6b5db, 0xa3a9f0d0b307b2b4));
static_assert(hashes::Murmur3_128::Value{"abcdefghijklmnop"} == digest(0xc4ca3ca3224cb723, 0x4333d695b331eb1a));

TEST(murmur, murmur3_32) {
    constexpr auto kWideCharsIsLong = sizeof(wchar_t) == 4;

    // hash(L"hello") != hash("hello") because its hashing bytes instead of characters
    EXPECT_EQ(hashes::Murmur3_32::hash("hello"), 0x248bfa47);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"hello"), !kWideCharsIsLong ? 0xd7c31989 : 0xd0e2ee4b);

    // shorter than 4 bytes
    EXPECT_EQ(hashes::Murmur3_32::hash("ab"), 0x9bbfd75f);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"ab"), !kWideCharsIsLong ? 0x165860ca : 0x7cf3789f);
    // exactly 4 bytes
    EXPECT_EQ(hashes::Murmur3_32::hash("abcd"), 0x43ed676a);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"abcd"), !kWideCharsIsLong ? 0x44fa9d34 : 0xb44ed6e7);
    // longer than 4 bytes but not a multiple of 4
    EXPECT_EQ(hashes::Murmur3_32::hash("abcdefg"), 0x883c9b06);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"abcdefg"), !kWideCharsIsLong ? 0x9516bf23 : 0x939ff012);
    // longer than 4 bytes and a multiple of 4
    EXPECT_EQ(hashes::Murmur3_32::hash("abcdefghijklmnop"), 0xe76291ed);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"abcdefghijklmnop"), !kWideCharsIsLong ? 0x22c9eb8 : 0xf75c9c46);
    // long strings with multiple blocks
    EXPECT_EQ(hashes::Murmur3_32::hash("This is a long string to test multiple blocks in the Murmur3 hash function implementation."), 0xedf8ff70);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"This is a long string to test multiple blocks in the Murmur3 hash function implementation."),
              !kWideCharsIsLong ? 0xaeb1e6d9 : 0x97a66461);
    // unicode characters
    EXPECT_EQ(hashes::Murmur3_32::hash(L"Hi あいうえお"), !kWideCharsIsLong ? 0x30412d92 : 0x76d77ff1);
    // tail bytes >= 0x80 must not be sign-extended
    EXPECT_EQ(hashes::Murmur3_32::hash("\xff"), 0xfd6cf10d);
    EXPECT_EQ(hashes::Murmur3_32::hash("ab\x80"), 0x87907ae4);
    EXPECT_EQ(hashes::Murmur3_32::hash("abcd\xff"), 0x3825dafc);
    // empty string
    EXPECT_EQ(hashes::Murmur3_32::hash(""), 0);
    EXPECT_EQ(hashes::Murmur3_32::hash("\0"), 0);
    EXPECT_EQ(hashes::Murmur3_32::hash(L""), 0);
    EXPECT_EQ(hashes::Murmur3_32::hash(L"\0"), 0);
}

TEST(murmur, murmur3_128) {
    constexpr auto kWideCharsIsLong = sizeof(wchar_t) == 4;

    EXPECT_EQ(hashes::Murmur3_128::hash(""), 0);
    EXPECT_EQ(hashes::Murmur3_128::hash("12345678"), digest(0x3b4a640638b1419c, 0x913b0e676bd42557));
    EXPECT_EQ(hashes::Murmur3_128::hash("abcdefghijklmno"), digest(0x8abe2451890c2ffb, 0x6a548c2d9c962a61));
    EXPECT_EQ(hashes::Murmur3_128::hash("abcdefghijklmnopq"), digest(0x7564747f88bda657, 0xecda499da1110de4));
    EXPECT_EQ(hashes::Murmur3_128::hash("The quick brown fox jumps over the lazy dog"), digest(0xe34bbc7bbc071b6c, 0x7a433ca9c49a9347));

    const std::uint8_t bytes[] = {0xff, 0x80, 0, 0x81, 0xaa};
    EXPECT_EQ(hashes::Murmur3_128{}(std::span<const std::uint8_t>{bytes}), digest(0x95dd1aac55d01489, 0xf4aaf7e00fba935e));
    EXPECT_EQ(hashes::Murmur3_128::hash(L"Hi あいうえお"),
              !kWideCharsIsLong ? digest(0xf9a80a65b64edc25, 0x054d062bbecd8c15) : digest(0x0a0905826c0463e3, 0x4c62aeafb87ffb5f));
}

TEST(murmur, seed) {
    using Seeded32 = hashes::Murmur3<std::uint32_t, 42>;
    using Seeded128 = hashes::Murmur3<numeric::Int128, 0xfedcba98>;

    EXPECT_EQ(Seeded32::hash("hello"), 0xe2dbd2e1);
    EXPECT_EQ(Seeded128::hash(std::string_view{"abcdefghijklmnopq"}), digest(0xa39b7fc1d2a0d16e, 0x9e8de25a8bf8415a));
}

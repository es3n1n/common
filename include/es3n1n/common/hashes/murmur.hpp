#pragma once
#include <algorithm>
#include <array>
#include <bit>

#include "es3n1n/common/hashes/base.hpp"
#include "es3n1n/common/numeric/endian.hpp"
#include "es3n1n/common/numeric/fixed_int.hpp"

namespace hashes {
    namespace detail {
        template <HashSize Ty>
        using MurmurWord = std::conditional_t<HashSizeOf<Ty, 32>, std::uint32_t, std::uint64_t>;

        template <HashSize HashTy, std::endian Endian = std::endian::little>
        struct MurmurParameters {
            using Ty = MurmurWord<HashTy>;
            static constexpr std::endian endian = Endian;

            static constexpr Ty c1 = sizeof(Ty) == 4 ? 0xcc9e2d51 : 0x87c37b91114253d5;
            static constexpr Ty c2 = sizeof(Ty) == 4 ? 0x1b873593 : 0x4cf5ad432745937f;

            static constexpr Ty r1 = sizeof(Ty) == 4 ? 15 : 31;
            static constexpr Ty r2 = sizeof(Ty) == 4 ? 13 : 27;
            static constexpr Ty r3 = 33;
            static constexpr Ty r4 = 31;
            static constexpr Ty m = 5;
            static constexpr Ty n = sizeof(Ty) == 4 ? 0xe6546b64 : 0x52dce729;
            static constexpr Ty n2 = 0x38495ab5;

            static constexpr Ty fmix_c1 = sizeof(Ty) == 4 ? 0x85ebca6b : 0xff51afd7ed558ccd;
            static constexpr Ty fmix_c2 = sizeof(Ty) == 4 ? 0xc2b2ae35 : 0xc4ceb9fe1a85ec53;
            static constexpr Ty fmix_shift_1 = sizeof(Ty) == 4 ? 16 : 33;
            static constexpr Ty fmix_shift_2 = sizeof(Ty) == 4 ? 13 : 33;
            static constexpr Ty fmix_shift_3 = sizeof(Ty) == 4 ? 16 : 33;
        };
    } // namespace detail

    /// \brief Murmur3 hash function
    /// \tparam Ty The size type for the hash
    /// \note This implementation hashes the sequence of bytes,
    ///     so hash(L"hello") and hash("hello") will produce different results
    /// \see https://en.wikipedia.org/wiki/MurmurHash
    template <detail::HashSizeOf<32, 128> Ty, std::uint32_t Seed = 0, typename Parameters = detail::MurmurParameters<Ty>>
    class Murmur3 : public HashFunction<Murmur3<Ty, Seed, Parameters>, Ty> {
        using WordTy = detail::MurmurWord<Ty>;

        template <detail::Hashable CharTy>
        [[nodiscard]] static constexpr WordTy read_imm(const std::span<CharTy> value) noexcept {
            std::array<std::remove_cv_t<CharTy>, sizeof(WordTy) / sizeof(CharTy)> chars = {};
            std::copy_n(value.begin(), std::min(value.size(), chars.size()), chars.begin());
            return numeric::to_endian(std::bit_cast<WordTy>(chars), Parameters::endian);
        }

        [[nodiscard]] static constexpr WordTy mix1(const WordTy k) noexcept {
            return std::rotl(k * Parameters::c1, Parameters::r1) * Parameters::c2;
        }

        [[nodiscard]] static constexpr WordTy mix2(const WordTy k) noexcept {
            return std::rotl(k * Parameters::c2, Parameters::r3) * Parameters::c1;
        }

        [[nodiscard]] static constexpr WordTy fmix(WordTy h) noexcept {
            h ^= h >> Parameters::fmix_shift_1;
            h *= Parameters::fmix_c1;
            h ^= h >> Parameters::fmix_shift_2;
            h *= Parameters::fmix_c2;
            h ^= h >> Parameters::fmix_shift_3;
            return h;
        }

    public:
        template <detail::Hashable CharTy>
        [[nodiscard]] static constexpr Ty hash_impl(const std::span<CharTy> value) noexcept
            requires(detail::HashSizeOf<Ty, 32>)
        {
            Ty h = Seed;

            const std::size_t len = value.size() * sizeof(CharTy);
            const std::size_t num_blocks = len / sizeof(Ty);

            for (std::size_t i = 0; i < num_blocks; ++i) {
                h ^= mix1(read_imm(value.subspan(i * sizeof(Ty) / sizeof(CharTy))));
                h = std::rotl(h, Parameters::r2);
                h = h * Parameters::m + Parameters::n;
            }

            if (const auto tail = value.subspan(num_blocks * sizeof(Ty) / sizeof(CharTy)); !tail.empty()) {
                h ^= mix1(read_imm(tail));
            }

            return fmix(h ^ static_cast<Ty>(len));
        }

        template <detail::Hashable CharTy>
        [[nodiscard]] static constexpr Ty hash_impl(std::span<CharTy> value) noexcept
            requires(detail::HashSizeOf<Ty, 128>)
        {
            constexpr std::size_t kWordChars = sizeof(WordTy) / sizeof(CharTy);
            const std::size_t len = value.size_bytes();

            WordTy h1 = Seed;
            WordTy h2 = Seed;

            while (value.size() >= 2 * kWordChars) {
                h1 ^= mix1(read_imm(value));
                h1 = std::rotl(h1, Parameters::r2) + h2;
                h1 = (h1 * Parameters::m) + Parameters::n;

                h2 ^= mix2(read_imm(value.subspan(kWordChars)));
                h2 = std::rotl(h2, Parameters::r4) + h1;
                h2 = (h2 * Parameters::m) + Parameters::n2;
                value = value.subspan(2 * kWordChars);
            }

            if (value.size() > kWordChars) {
                h2 ^= mix2(read_imm(value.subspan(kWordChars)));
            }
            if (!value.empty()) {
                h1 ^= mix1(read_imm(value));
            }

            h1 ^= len;
            h2 ^= len;

            h1 += h2;
            h2 += h1;

            h1 = fmix(h1);
            h2 = fmix(h2);

            h1 += h2;
            h2 += h1;

            return (Ty{h2} << 64) | h1;
        }
    };

    using Murmur3_32 = Murmur3<std::uint32_t>;
    using Murmur3_128 = Murmur3<numeric::Int128>;
} // namespace hashes

[[nodiscard]] consteval std::uint32_t operator""_murmur3_32(const char* value, std::size_t size) noexcept {
    return hashes::Murmur3_32::hash(std::span(value, size));
}

[[nodiscard]] consteval numeric::Int128 operator""_murmur3_128(const char* value, std::size_t size) noexcept {
    return hashes::Murmur3_128::hash(std::span(value, size));
}

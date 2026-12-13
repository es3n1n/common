#include <array>
#include <benchmark/benchmark.h>
#include <es3n1n/common/numeric/fixed_int.hpp>
#include <es3n1n/common/options.hpp>
#include <functional>
#include <random>
#include <utility>

namespace {
    using numeric::Int128;

    template <typename Ty>
    [[nodiscard]] Ty make_operand(std::mt19937_64& rng, const std::size_t bits) {
        /// Set the leading bit so division always sees the requested operand widths
        const std::uint64_t high = (rng() >> 1U) | (1ULL << 62U);
        const std::uint64_t low = rng();
        if constexpr (std::is_same_v<Ty, Int128>) {
            return ((Ty{high} << 64U) | low) >> (127U - bits);
        }
#if defined(COMMON_HAS_NATIVE_INT128)
        else {
            const auto combined = (static_cast<__uint128_t>(high) << 64U) | low;
            return static_cast<Ty>(combined >> (127U - bits));
        }
#endif
    }

    template <typename Ty>
    void bm_fixed_int(benchmark::State& state, auto operation) {
        const auto lhs_bits = static_cast<std::size_t>(state.range(0));
        const auto rhs_bits = static_cast<std::size_t>(state.range(1));

        std::mt19937_64 rng{42}; // NOLINT(cert-msc51-cpp, cert-msc32-c, bugprone-random-generator-seed)
        std::array<std::pair<Ty, Ty>, 256> inputs = {};
        for (auto& [lhs, rhs] : inputs) {
            lhs = make_operand<Ty>(rng, lhs_bits);
            rhs = make_operand<Ty>(rng, rhs_bits);
        }

        std::size_t index = 0;
        for (auto _ : state) {
            const auto& [lhs, rhs] = inputs[index++ % inputs.size()];
            auto result = operation(lhs, rhs);
            benchmark::DoNotOptimize(result);
        }
    }

    void division_widths(benchmark::internal::Benchmark* benchmark) {
        benchmark->Args({126, 32})->Args({126, 64})->Args({126, 120});
    }

    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, add, std::plus<>{})->Args({126, 126});
    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, subtract, std::minus<>{})->Args({126, 126});
    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, multiply, std::multiplies<>{})->Args({63, 63});
    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, divide, std::divides<>{})->Apply(division_widths);
    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, modulo, std::modulus<>{})->Apply(division_widths);
    BENCHMARK_CAPTURE(bm_fixed_int<Int128>, bit_xor, std::bit_xor<>{})->Args({126, 126});

    //

#if defined(COMMON_HAS_NATIVE_INT128)
    using NativeInt128 = __int128_t;

    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, add, std::plus<>{})->Args({126, 126});
    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, subtract, std::minus<>{})->Args({126, 126});
    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, multiply, std::multiplies<>{})->Args({63, 63});
    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, divide, std::divides<>{})->Apply(division_widths);
    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, modulo, std::modulus<>{})->Apply(division_widths);
    BENCHMARK_CAPTURE(bm_fixed_int<NativeInt128>, bit_xor, std::bit_xor<>{})->Args({126, 126});
#endif
} // namespace

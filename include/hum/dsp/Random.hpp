#pragma once

#include <cstdint>

namespace hum::dsp
{
    /// Per-instance SplitMix64 generator for deterministic DSP. Copying copies the current state.
    /// Use a separate instance for each caller that needs to advance its own sequence.
    class Random
    {
    public:
        /// Use the seed directly as the initial state. Every seed, including zero, is valid.
        /// @param seed Initial state.
        explicit constexpr Random(std::uint64_t seed) noexcept : state_(seed) {}

        /// Restart the sequence from the supplied seed.
        /// @param seed Replacement initial state.
        constexpr void reseed(std::uint64_t seed) noexcept
        {
            state_ = seed;
        }

        /// Advance the generator once.
        /// @return The next 64-bit unsigned integer.
        [[nodiscard]] constexpr std::uint64_t next_uint64() noexcept
        {
            state_ += std::uint64_t{0x9e3779b97f4a7c15};
            std::uint64_t bits = state_;
            bits = (bits ^ (bits >> 30)) * std::uint64_t{0xbf58476d1ce4e5b9};
            bits = (bits ^ (bits >> 27)) * std::uint64_t{0x94d049bb133111eb};
            return bits ^ (bits >> 31);
        }

        /// Advance the generator once.
        /// @return An equiprobable grid point in [-1, 1) spaced by 2^-23.
        [[nodiscard]] constexpr float next_signed_float() noexcept
        {
            const auto upper_bits = next_uint64() >> 40;
            return static_cast<float>(upper_bits) * 0x1p-23f - 1.0f;
        }

    private:
        std::uint64_t state_;
    };
}

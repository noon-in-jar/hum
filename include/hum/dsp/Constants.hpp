#pragma once

#include <concepts>
#include <numbers>

namespace hum::dsp
{
    /// Pi, the ratio of a circle's circumference to its diameter.
    template<std::floating_point T>
    inline constexpr T pi = std::numbers::pi_v<T>;

    /// Radians in one cycle.
    template<std::floating_point T>
    inline constexpr T two_pi = T{2} * pi<T>;

    /// Radians in a quarter cycle.
    template<std::floating_point T>
    inline constexpr T half_pi = pi<T> / T{2};

    /// Square root of two.
    template<std::floating_point T>
    inline constexpr T sqrt_two = std::numbers::sqrt2_v<T>;

    /// Default A4 tuning, in hertz.
    inline constexpr int default_a4_frequency = 440;

    /// Compatibility name for the default A4 tuning in hertz.
    inline constexpr int a4_reference_frequency = default_a4_frequency;

    /// MIDI note number of A4.
    inline constexpr int a4_midi_note = 69;

    /// Equal-tempered semitones in an octave.
    inline constexpr int semitones_per_octave = 12;

    /// Cents in a semitone.
    inline constexpr int cents_per_semitone = 100;

    /// Cents in an octave.
    inline constexpr int cents_per_octave = semitones_per_octave * cents_per_semitone;
}

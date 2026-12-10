#include <hum/dsp/Conversions.hpp>

namespace hum::dsp
{
    namespace
    {
        template<std::floating_point T>
        [[nodiscard]] T note_to_frequency(T note, T reference_frequency) noexcept
        {
            if (!is_finite(note) || !is_valid_frequency(reference_frequency, FrequencyDomain::positive))
                return std::numeric_limits<T>::quiet_NaN();

            // Bound the octave shift before converting it to an integer. Include subnormals.
            constexpr int exponent_span = std::numeric_limits<T>::max_exponent
                - std::numeric_limits<T>::min_exponent + std::numeric_limits<T>::digits + 2;
            const T octaves = semitones_to_octaves(note - T{a4_midi_note});
            if (octaves > T{exponent_span})
                return std::numeric_limits<T>::infinity();
            if (octaves < -T{exponent_span})
                return T{0};

            int reference_exponent{};
            const T reference_fraction = std::frexp(reference_frequency, &reference_exponent);
            const int whole_octaves = static_cast<int>(octaves);
            const T multiplier = std::exp2(octaves - static_cast<T>(whole_octaves));
            return std::ldexp(reference_fraction * multiplier, reference_exponent + whole_octaves);
        }

        template<std::floating_point T>
        [[nodiscard]] T frequency_to_note(T frequency, T reference_frequency) noexcept
        {
            if (!is_valid_frequency(frequency, FrequencyDomain::positive)
                || !is_valid_frequency(reference_frequency, FrequencyDomain::positive))
                return std::numeric_limits<T>::quiet_NaN();

            int frequency_exponent{};
            int reference_exponent{};
            const T frequency_fraction = std::frexp(frequency, &frequency_exponent);
            const T reference_fraction = std::frexp(reference_frequency, &reference_exponent);
            const T octaves = static_cast<T>(frequency_exponent - reference_exponent)
                + ratio_to_octaves(frequency_fraction / reference_fraction);
            return std::fma(octaves, T{semitones_per_octave}, T{a4_midi_note});
        }
    }

    float midi_note_to_hz(float note, float reference_frequency) noexcept
    {
        return note_to_frequency(note, reference_frequency);
    }

    double midi_note_to_hz(double note, double reference_frequency) noexcept
    {
        return note_to_frequency(note, reference_frequency);
    }

    float hz_to_midi_note(float frequency, float reference_frequency) noexcept
    {
        return frequency_to_note(frequency, reference_frequency);
    }

    double hz_to_midi_note(double frequency, double reference_frequency) noexcept
    {
        return frequency_to_note(frequency, reference_frequency);
    }
}

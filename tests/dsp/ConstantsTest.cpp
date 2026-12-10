#include <hum/dsp/Constants.hpp>

static_assert(hum::dsp::pi<float> == 3.14159265358979323846f);
static_assert(hum::dsp::pi<double> == 3.14159265358979323846);
static_assert(hum::dsp::two_pi<double> == 6.28318530717958647692);
static_assert(hum::dsp::half_pi<float> == 1.57079632679489661923f);
static_assert(hum::dsp::sqrt_two<float> == 1.41421356237309504880f);
static_assert(hum::dsp::sqrt_two<double> == 1.41421356237309504880);
static_assert(hum::dsp::a4_reference_frequency == 440);
static_assert(hum::dsp::a4_midi_note == 69);
static_assert(hum::dsp::semitones_per_octave == 12);
static_assert(hum::dsp::cents_per_semitone == 100);
static_assert(hum::dsp::cents_per_octave == 1200);

static_assert(hum::dsp::default_a4_frequency == 440);

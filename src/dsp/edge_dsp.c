#include "edge_dsp/edge_dsp.h"

#include <math.h>
#include <stdint.h>

static const double edge_dsp_two_pi = 6.283185307179586476925286766559;

static int edge_dsp_is_power_of_two(size_t value) {
    return value != 0U && (value & (value - 1U)) == 0U;
}

static edge_dsp_status edge_dsp_transform(const edge_dsp_complex* input,
                                          edge_dsp_complex* output, size_t count,
                                          int inverse) {
    size_t index;
    size_t reversed = 0U;
    size_t length;

    if (input == NULL || output == NULL || input == output) {
        return EDGE_DSP_INVALID_ARGUMENT;
    }
    if (!edge_dsp_is_power_of_two(count)) {
        return EDGE_DSP_INVALID_SIZE;
    }
    if (count > SIZE_MAX / sizeof(*input)) {
        return EDGE_DSP_INVALID_SIZE;
    }
    {
        const size_t bytes = count * sizeof(*input);
        const uintptr_t input_start = (uintptr_t)input;
        const uintptr_t output_start = (uintptr_t)output;
        if (input_start > UINTPTR_MAX - bytes || output_start > UINTPTR_MAX - bytes) {
            return EDGE_DSP_INVALID_SIZE;
        }
        if (input_start < output_start + bytes && output_start < input_start + bytes) {
            return EDGE_DSP_INVALID_ARGUMENT;
        }
    }

    for (index = 0U; index < count; ++index) {
        size_t bit;
        if (!isfinite(input[index].real) || !isfinite(input[index].imag)) {
            return EDGE_DSP_NONFINITE_INPUT;
        }
        output[reversed] = input[index];
        bit = count >> 1U;
        while (bit != 0U && (reversed & bit) != 0U) {
            reversed ^= bit;
            bit >>= 1U;
        }
        reversed ^= bit;
    }

    for (length = 2U; length <= count; length <<= 1U) {
        const double angle = (inverse != 0 ? edge_dsp_two_pi : -edge_dsp_two_pi) /
                             (double)length;
        const edge_dsp_complex step = {cos(angle), sin(angle)};
        const size_t half = length >> 1U;
        size_t block;
        for (block = 0U; block < count; block += length) {
            edge_dsp_complex twiddle = {1.0, 0.0};
            size_t offset;
            for (offset = 0U; offset < half; ++offset) {
                edge_dsp_complex* even = output + block + offset;
                edge_dsp_complex* odd = even + half;
                const edge_dsp_complex product = {
                    odd->real * twiddle.real - odd->imag * twiddle.imag,
                    odd->real * twiddle.imag + odd->imag * twiddle.real};
                const edge_dsp_complex original_even = *even;
                const edge_dsp_complex next_twiddle = {
                    twiddle.real * step.real - twiddle.imag * step.imag,
                    twiddle.real * step.imag + twiddle.imag * step.real};
                even->real = original_even.real + product.real;
                even->imag = original_even.imag + product.imag;
                odd->real = original_even.real - product.real;
                odd->imag = original_even.imag - product.imag;
                twiddle = next_twiddle;
            }
        }
        if (length == count) {
            break;
        }
    }

    if (inverse != 0) {
        edge_dsp_complex* current = output;
        const edge_dsp_complex* const end = output + count;
        while (current != end) {
            current->real /= (double)count;
            current->imag /= (double)count;
            ++current;
        }
    }
    return EDGE_DSP_OK;
}

edge_dsp_status edge_dsp_fft(const edge_dsp_complex* input, edge_dsp_complex* output,
                             size_t count) {
    return edge_dsp_transform(input, output, count, 0);
}

edge_dsp_status edge_dsp_ifft(const edge_dsp_complex* input, edge_dsp_complex* output,
                              size_t count) {
    return edge_dsp_transform(input, output, count, 1);
}

edge_dsp_status edge_dsp_fir(const double* samples, size_t sample_count,
                             const double* coefficients, size_t tap_count, double* output) {
    size_t sample_index;
    if (samples == NULL || coefficients == NULL || output == NULL || samples == output) {
        return EDGE_DSP_INVALID_ARGUMENT;
    }
    if (sample_count == 0U || tap_count == 0U) {
        return EDGE_DSP_INVALID_SIZE;
    }
    if (sample_count > SIZE_MAX / sizeof(*samples) ||
        tap_count > SIZE_MAX / sizeof(*coefficients)) {
        return EDGE_DSP_INVALID_SIZE;
    }
    {
        const uintptr_t sample_start = (uintptr_t)samples;
        const uintptr_t coefficient_start = (uintptr_t)coefficients;
        const uintptr_t output_start = (uintptr_t)output;
        const size_t sample_bytes = sample_count * sizeof(*samples);
        const size_t coefficient_bytes = tap_count * sizeof(*coefficients);
        if (sample_start > UINTPTR_MAX - sample_bytes ||
            coefficient_start > UINTPTR_MAX - coefficient_bytes ||
            output_start > UINTPTR_MAX - sample_bytes) {
            return EDGE_DSP_INVALID_SIZE;
        }
        if ((sample_start < output_start + sample_bytes &&
             output_start < sample_start + sample_bytes) ||
            (coefficient_start < output_start + sample_bytes &&
             output_start < coefficient_start + coefficient_bytes)) {
            return EDGE_DSP_INVALID_ARGUMENT;
        }
    }
    for (sample_index = 0U; sample_index < sample_count; ++sample_index) {
        size_t tap_index;
        double sum = 0.0;
        if (!isfinite(samples[sample_index])) {
            return EDGE_DSP_NONFINITE_INPUT;
        }
        for (tap_index = 0U; tap_index < tap_count && tap_index <= sample_index; ++tap_index) {
            if (!isfinite(coefficients[tap_index])) {
                return EDGE_DSP_NONFINITE_INPUT;
            }
            sum += coefficients[tap_index] * samples[sample_index - tap_index];
        }
        output[sample_index] = sum;
    }
    return EDGE_DSP_OK;
}

edge_dsp_status edge_dsp_sample_sine(double amplitude, double frequency_hz,
                                     double sample_rate_hz, double phase_radians,
                                     double* output, size_t count) {
    size_t index;
    if (output == NULL || !isfinite(amplitude) || !isfinite(frequency_hz) ||
        !isfinite(sample_rate_hz) || !isfinite(phase_radians) || sample_rate_hz <= 0.0) {
        return EDGE_DSP_INVALID_ARGUMENT;
    }
    if (count == 0U) {
        return EDGE_DSP_INVALID_SIZE;
    }
    for (index = 0U; index < count; ++index) {
        output[index] = amplitude *
                        sin(phase_radians + edge_dsp_two_pi * frequency_hz * (double)index /
                                                sample_rate_hz);
    }
    return EDGE_DSP_OK;
}

edge_dsp_status edge_dsp_snr_db(const double* reference, const double* measured, size_t count,
                                double* output_db) {
    size_t index;
    long double signal_power = 0.0L;
    long double noise_power = 0.0L;
    if (reference == NULL || measured == NULL || output_db == NULL) {
        return EDGE_DSP_INVALID_ARGUMENT;
    }
    if (count == 0U) {
        return EDGE_DSP_INVALID_SIZE;
    }
    for (index = 0U; index < count; ++index) {
        const long double signal = (long double)reference[index];
        const long double noise = signal - (long double)measured[index];
        if (!isfinite(reference[index]) || !isfinite(measured[index])) {
            return EDGE_DSP_NONFINITE_INPUT;
        }
        signal_power += signal * signal;
        noise_power += noise * noise;
    }
    if (noise_power == 0.0L) {
        *output_db = INFINITY;
    } else if (signal_power == 0.0L) {
        *output_db = -INFINITY;
    } else {
        *output_db = 10.0 * log10((double)(signal_power / noise_power));
    }
    return EDGE_DSP_OK;
}

#ifndef EDGE_DSP_EDGE_DSP_H
#define EDGE_DSP_EDGE_DSP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum edge_dsp_status {
    EDGE_DSP_OK = 0,
    EDGE_DSP_INVALID_ARGUMENT = 1,
    EDGE_DSP_INVALID_SIZE = 2,
    EDGE_DSP_NONFINITE_INPUT = 3
} edge_dsp_status;

typedef struct edge_dsp_complex {
    double real;
    double imag;
} edge_dsp_complex;

/* All buffers are caller-owned. FFT input and output must not overlap. */
edge_dsp_status edge_dsp_fft(const edge_dsp_complex* input, edge_dsp_complex* output,
                             size_t count);
edge_dsp_status edge_dsp_ifft(const edge_dsp_complex* input, edge_dsp_complex* output,
                              size_t count);

/* Output has sample_count elements and must not overlap either input buffer. */
edge_dsp_status edge_dsp_fir(const double* samples, size_t sample_count,
                             const double* coefficients, size_t tap_count, double* output);

edge_dsp_status edge_dsp_sample_sine(double amplitude, double frequency_hz,
                                     double sample_rate_hz, double phase_radians,
                                     double* output, size_t count);

/* Returns +INFINITY for an exact match, including two all-zero signals. */
edge_dsp_status edge_dsp_snr_db(const double* reference, const double* measured, size_t count,
                                double* output_db);

#ifdef __cplusplus
}
#endif

#endif

#include "edge_dsp/edge_dsp.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>

namespace {

template <typename T> using MallocBuffer = std::unique_ptr<T, decltype(&std::free)>;

template <typename Function>
[[nodiscard]] double measure_microseconds(std::size_t iterations, Function&& function) {
    const auto started = std::chrono::steady_clock::now();
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        function();
    }
    const auto elapsed = std::chrono::steady_clock::now() - started;
    return std::chrono::duration<double, std::micro>(elapsed).count() /
           static_cast<double>(iterations);
}

} // namespace

int main() {
    constexpr std::size_t count = 256U;
    constexpr std::size_t iterations = 20000U;
    MallocBuffer<double> samples(static_cast<double*>(std::malloc(count * sizeof(double))),
                                 &std::free);
    MallocBuffer<double> filtered(static_cast<double*>(std::malloc(count * sizeof(double))),
                                  &std::free);
    MallocBuffer<edge_dsp_complex> input(
        static_cast<edge_dsp_complex*>(std::malloc(count * sizeof(edge_dsp_complex))), &std::free);
    MallocBuffer<edge_dsp_complex> spectrum(
        static_cast<edge_dsp_complex*>(std::malloc(count * sizeof(edge_dsp_complex))), &std::free);
    if (!samples || !filtered || !input || !spectrum) {
        std::cerr << "allocation failed\n";
        return 2;
    }
    if (edge_dsp_sample_sine(1.0, 64.0, 1024.0, 0.0, samples.get(), count) != EDGE_DSP_OK) {
        return 2;
    }
    for (std::size_t index = 0; index < count; ++index) {
        input.get()[index] = edge_dsp_complex{samples.get()[index], 0.0};
    }
    constexpr std::array<double, 5> coefficients{0.2, 0.2, 0.2, 0.2, 0.2};
    const double fft_us = measure_microseconds(
        iterations, [&] { static_cast<void>(edge_dsp_fft(input.get(), spectrum.get(), count)); });
    const double fir_us = measure_microseconds(iterations, [&] {
        static_cast<void>(edge_dsp_fir(samples.get(), count, coefficients.data(),
                                       coefficients.size(), filtered.get()));
    });
    const double checksum =
        std::hypot(spectrum.get()[16].real, spectrum.get()[16].imag) + filtered.get()[count - 1U];
    std::cout << "{\"samples\":" << count << ",\"iterations\":" << iterations
              << ",\"fft_mean_us\":" << fft_us << ",\"fir_mean_us\":" << fir_us
              << ",\"checksum\":" << checksum << "}\n";
    return 0;
}

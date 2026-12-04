#include "edge_dsp/edge_dsp.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

#include <gtest/gtest.h>

namespace {

TEST(DspTest, ImpulseFftIsFlatAndIfftRoundTrips) {
    std::array<edge_dsp_complex, 8> input{};
    std::array<edge_dsp_complex, 8> spectrum{};
    std::array<edge_dsp_complex, 8> restored{};
    input[0].real = 1.0;

    ASSERT_EQ(edge_dsp_fft(input.data(), spectrum.data(), input.size()), EDGE_DSP_OK);
    for (const auto& bin : spectrum) {
        EXPECT_NEAR(bin.real, 1.0, 1e-12);
        EXPECT_NEAR(bin.imag, 0.0, 1e-12);
    }
    ASSERT_EQ(edge_dsp_ifft(spectrum.data(), restored.data(), spectrum.size()), EDGE_DSP_OK);
    for (std::size_t index = 0; index < input.size(); ++index) {
        EXPECT_NEAR(restored[index].real, input[index].real, 1e-12);
        EXPECT_NEAR(restored[index].imag, 0.0, 1e-12);
    }
}

TEST(DspTest, SampledSineHasExpectedFrequencyBin) {
    std::array<double, 256> samples{};
    std::array<edge_dsp_complex, 256> input{};
    std::array<edge_dsp_complex, 256> spectrum{};
    ASSERT_EQ(edge_dsp_sample_sine(1.0, 64.0, 1024.0, 0.0, samples.data(), samples.size()),
              EDGE_DSP_OK);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        input[index].real = samples[index];
    }
    ASSERT_EQ(edge_dsp_fft(input.data(), spectrum.data(), spectrum.size()), EDGE_DSP_OK);
    EXPECT_NEAR(std::hypot(spectrum[16].real, spectrum[16].imag), 128.0, 1e-9);
    EXPECT_NEAR(std::hypot(spectrum[15].real, spectrum[15].imag), 0.0, 1e-9);
}

TEST(DspTest, FirUsesZeroInitialConditions) {
    constexpr std::array<double, 4> input{1.0, 2.0, 3.0, 4.0};
    constexpr std::array<double, 2> coefficients{0.5, 0.5};
    std::array<double, 4> output{};
    ASSERT_EQ(edge_dsp_fir(input.data(), input.size(), coefficients.data(), coefficients.size(),
                           output.data()),
              EDGE_DSP_OK);
    EXPECT_EQ(output, (std::array<double, 4>{0.5, 1.5, 2.5, 3.5}));
}

TEST(DspTest, SnrIsDeterministicAndExactMatchIsInfinite) {
    constexpr std::array<double, 4> reference{1.0, -1.0, 1.0, -1.0};
    constexpr std::array<double, 4> measured{0.9, -0.9, 0.9, -0.9};
    double snr = 0.0;
    ASSERT_EQ(edge_dsp_snr_db(reference.data(), measured.data(), reference.size(), &snr),
              EDGE_DSP_OK);
    EXPECT_NEAR(snr, 20.0, 1e-12);
    ASSERT_EQ(edge_dsp_snr_db(reference.data(), reference.data(), reference.size(), &snr),
              EDGE_DSP_OK);
    EXPECT_TRUE(std::isinf(snr));
    EXPECT_GT(snr, 0.0);
}

TEST(DspTest, RejectsInvalidSizesAliasingAndNonfiniteInput) {
    std::array<edge_dsp_complex, 3> complex{};
    std::array<edge_dsp_complex, 3> complex_output{};
    std::array<double, 2> values{1.0, std::numeric_limits<double>::infinity()};
    std::array<double, 2> output{};
    constexpr std::array<double, 1> coefficient{1.0};
    EXPECT_EQ(edge_dsp_fft(complex.data(), complex.data(), complex.size()),
              EDGE_DSP_INVALID_ARGUMENT);
    EXPECT_EQ(edge_dsp_fft(complex.data(), complex_output.data(), complex.size()),
              EDGE_DSP_INVALID_SIZE);
    EXPECT_EQ(edge_dsp_fft(complex.data(), complex.data() + 1, 2), EDGE_DSP_INVALID_ARGUMENT);
    EXPECT_EQ(edge_dsp_fft(complex.data(), complex.data(), 0), EDGE_DSP_INVALID_ARGUMENT);
    EXPECT_EQ(edge_dsp_fir(values.data(), values.size(), coefficient.data(), coefficient.size(),
                           output.data()),
              EDGE_DSP_NONFINITE_INPUT);
}

} // namespace

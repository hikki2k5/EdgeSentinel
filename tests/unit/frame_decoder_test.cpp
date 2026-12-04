#include "edgesentinel/frame_decoder.hpp"

#include "edgesentinel/protocol.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace {

[[nodiscard]] std::vector<std::uint8_t> bytes(std::string_view value) {
    return {value.begin(), value.end()};
}

TEST(FrameDecoderTest, AcceptsFragmentedHeaderAndBody) {
    edgesentinel::FrameDecoder decoder(64U, 128U);
    const auto framed = bytes(edgesentinel::frame_payload("hello"));
    std::vector<std::string> frames;

    EXPECT_EQ(decoder.append(std::span(framed).first(2), frames),
              edgesentinel::FrameDecodeStatus::ok);
    EXPECT_TRUE(frames.empty());
    EXPECT_EQ(decoder.append(std::span(framed).subspan(2, 3), frames),
              edgesentinel::FrameDecodeStatus::ok);
    EXPECT_TRUE(frames.empty());
    EXPECT_EQ(decoder.append(std::span(framed).subspan(5), frames),
              edgesentinel::FrameDecodeStatus::ok);
    ASSERT_EQ(frames.size(), 1U);
    EXPECT_EQ(frames[0], "hello");
    EXPECT_EQ(decoder.buffered_bytes(), 0U);
}

TEST(FrameDecoderTest, ExtractsCoalescedFrames) {
    edgesentinel::FrameDecoder decoder(64U, 128U);
    const auto combined =
        bytes(edgesentinel::frame_payload("one") + edgesentinel::frame_payload("two"));
    std::vector<std::string> frames;
    EXPECT_EQ(decoder.append(combined, frames), edgesentinel::FrameDecodeStatus::ok);
    EXPECT_EQ(frames, (std::vector<std::string>{"one", "two"}));
}

TEST(FrameDecoderTest, RejectsZeroAndOversizedLengths) {
    {
        edgesentinel::FrameDecoder decoder(8U, 16U);
        const std::vector<std::uint8_t> zero{0U, 0U, 0U, 0U};
        std::vector<std::string> frames;
        EXPECT_EQ(decoder.append(zero, frames), edgesentinel::FrameDecodeStatus::invalid_length);
    }
    {
        edgesentinel::FrameDecoder decoder(8U, 16U);
        const std::vector<std::uint8_t> oversized{0U, 0U, 0U, 9U};
        std::vector<std::string> frames;
        EXPECT_EQ(decoder.append(oversized, frames),
                  edgesentinel::FrameDecodeStatus::invalid_length);
    }
}

TEST(FrameDecoderTest, EnforcesInputBufferBound) {
    edgesentinel::FrameDecoder decoder(8U, 12U);
    const std::vector<std::uint8_t> partial{0U, 0U, 0U, 8U, 1U, 2U, 3U};
    std::vector<std::string> frames;
    EXPECT_EQ(decoder.append(partial, frames), edgesentinel::FrameDecodeStatus::ok);
    const std::vector<std::uint8_t> excess(6U, 0U);
    EXPECT_EQ(decoder.append(excess, frames), edgesentinel::FrameDecodeStatus::input_overflow);
}

} // namespace

#include "edgesentinel/frame_decoder.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace edgesentinel {

FrameDecoder::FrameDecoder(std::uint32_t max_frame_bytes, std::size_t max_buffer_bytes)
    : max_frame_bytes_(max_frame_bytes), max_buffer_bytes_(max_buffer_bytes) {
    if (max_frame_bytes == 0U ||
        max_buffer_bytes < static_cast<std::size_t>(max_frame_bytes) + 4U) {
        throw std::invalid_argument("invalid frame decoder bounds");
    }
    buffer_.reserve(std::min(max_buffer_bytes_, static_cast<std::size_t>(max_frame_bytes_) + 4U));
}

FrameDecodeStatus FrameDecoder::append(std::span<const std::uint8_t> bytes,
                                       std::vector<std::string>& frames) {
    if (failed_) {
        return FrameDecodeStatus::invalid_length;
    }
    if (bytes.size() > max_buffer_bytes_ - buffer_.size()) {
        failed_ = true;
        return FrameDecodeStatus::input_overflow;
    }
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());

    std::size_t consumed = 0;
    while (buffer_.size() - consumed >= 4U) {
        const auto* header = buffer_.data() + consumed;
        const std::uint32_t length = (static_cast<std::uint32_t>(header[0]) << 24U) |
                                     (static_cast<std::uint32_t>(header[1]) << 16U) |
                                     (static_cast<std::uint32_t>(header[2]) << 8U) |
                                     static_cast<std::uint32_t>(header[3]);
        if (length == 0U || length > max_frame_bytes_) {
            failed_ = true;
            return FrameDecodeStatus::invalid_length;
        }
        const std::size_t frame_bytes = static_cast<std::size_t>(length) + 4U;
        if (buffer_.size() - consumed < frame_bytes) {
            break;
        }
        const auto* payload = reinterpret_cast<const char*>(header + 4U);
        frames.emplace_back(payload, static_cast<std::size_t>(length));
        consumed += frame_bytes;
    }

    if (consumed > 0U) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(consumed));
    }
    return FrameDecodeStatus::ok;
}

} // namespace edgesentinel

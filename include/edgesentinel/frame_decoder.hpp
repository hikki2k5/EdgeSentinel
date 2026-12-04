#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace edgesentinel {

enum class FrameDecodeStatus { ok, invalid_length, input_overflow };

class FrameDecoder final {
  public:
    FrameDecoder(std::uint32_t max_frame_bytes, std::size_t max_buffer_bytes);

    [[nodiscard]] FrameDecodeStatus append(std::span<const std::uint8_t> bytes,
                                           std::vector<std::string>& frames);
    [[nodiscard]] std::size_t buffered_bytes() const noexcept { return buffer_.size(); }

  private:
    std::uint32_t max_frame_bytes_;
    std::size_t max_buffer_bytes_;
    std::vector<std::uint8_t> buffer_;
    bool failed_{false};
};

} // namespace edgesentinel

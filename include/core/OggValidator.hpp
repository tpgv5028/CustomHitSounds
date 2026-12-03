#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace chs {
    struct OggInfo {
        bool valid = false;
        std::string error;     // why the file was rejected
        int channels = 0;
        int sampleRate = 0;
        double seconds = 0.0;
    };

    inline constexpr std::uintmax_t kMaxFileBytes = 5 * 1024 * 1024;
    inline constexpr double kMaxSeconds = 5.0;

    /// Structural check of an OGG Vorbis file: every page, every page checksum, the Vorbis
    /// identification header, the end-of-stream mark and the duration. Never throws.
    OggInfo ValidateOgg(std::filesystem::path const& path) noexcept;
}

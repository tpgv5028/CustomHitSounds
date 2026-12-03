#include "core/OggValidator.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>

namespace chs {
namespace {
    std::uint32_t PageCrc(std::uint8_t const* data, std::size_t size) {
        static auto const table = [] {
            std::array<std::uint32_t, 256> t{};
            for (std::uint32_t i = 0; i < 256; i++) {
                std::uint32_t r = i << 24;
                for (int j = 0; j < 8; j++) r = (r & 0x80000000u) ? (r << 1) ^ 0x04c11db7u : r << 1;
                t[i] = r;
            }
            return t;
        }();
        std::uint32_t crc = 0;
        for (std::size_t i = 0; i < size; i++) {
            std::uint8_t byte = (i >= 22 && i < 26) ? 0 : data[i];  // the stored CRC counts as zero
            crc = (crc << 8) ^ table[((crc >> 24) ^ byte) & 0xff];
        }
        return crc;
    }

    std::uint32_t Le32(std::uint8_t const* p) {
        return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
    }
    std::uint64_t Le64(std::uint8_t const* p) { return Le32(p) | (static_cast<std::uint64_t>(Le32(p + 4)) << 32); }

    OggInfo Fail(std::string why) {
        OggInfo info;
        info.error = std::move(why);
        return info;
    }

    OggInfo Parse(std::vector<std::uint8_t> const& d) {
        OggInfo info;
        std::size_t pos = 0;
        std::uint32_t serial = 0;
        std::uint64_t lastGranule = 0;
        bool first = true, ended = false;

        while (pos < d.size()) {
            if (ended) return Fail("Extra data after end of stream");
            if (d.size() - pos < 27 || std::memcmp(&d[pos], "OggS", 4) != 0 || d[pos + 4] != 0)
                return Fail(first ? "Not an OGG file" : "Corrupt or incomplete file");
            std::uint8_t flags = d[pos + 5];
            std::size_t segments = d[pos + 26];
            if (d.size() - pos < 27 + segments) return Fail("Incomplete file");
            std::size_t body = 0;
            for (std::size_t i = 0; i < segments; i++) body += d[pos + 27 + i];
            std::size_t pageSize = 27 + segments + body;
            if (d.size() - pos < pageSize) return Fail("Incomplete file");
            if (PageCrc(&d[pos], pageSize) != Le32(&d[pos + 22])) return Fail("Checksum error (corrupt file)");

            if (first) {
                std::uint8_t const* packet = &d[pos + 27 + segments];
                if (!(flags & 0x02)) return Fail("Missing start of stream");
                if (body >= 8 && std::memcmp(packet, "OpusHead", 8) == 0) return Fail("Opus is not supported; use OGG Vorbis");
                if (body < 30 || std::memcmp(packet, "\x01vorbis", 7) != 0) return Fail("Not OGG Vorbis audio");
                info.channels = packet[11];
                std::uint32_t rate = Le32(packet + 12);
                if (info.channels < 1 || info.channels > 2) return Fail("Only mono or stereo is supported");
                if (rate < 8000 || rate > 192000) return Fail("Unsupported sample rate");
                info.sampleRate = static_cast<int>(rate);
                serial = Le32(&d[pos + 14]);
                first = false;
            } else if (Le32(&d[pos + 14]) != serial) {
                return Fail("Multiple streams are not supported");
            }

            std::uint64_t granule = Le64(&d[pos + 6]);
            if (granule != UINT64_MAX) lastGranule = granule;
            ended = (flags & 0x04) != 0;
            pos += pageSize;
        }

        if (first) return Fail("Empty file");
        if (!ended) return Fail("Incomplete file (still copying?)");
        info.seconds = static_cast<double>(lastGranule) / info.sampleRate;
        if (lastGranule == 0) return Fail("File contains no audio");
        if (info.seconds > kMaxSeconds) return Fail("Longer than 5 seconds");
        info.valid = true;
        return info;
    }
}

OggInfo ValidateOgg(std::filesystem::path const& path) noexcept {
    try {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec)) return Fail("File not found");
        auto size = std::filesystem::file_size(path, ec);
        if (ec) return Fail("Cannot read file");
        if (size > kMaxFileBytes) return Fail("Larger than 5 MB");
        std::ifstream in(path, std::ios::binary);
        if (!in) return Fail("Cannot read file");
        std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
        if (size && !in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size)))
            return Fail("Cannot read file");
        return Parse(data);
    } catch (std::exception const& e) {
        return Fail(e.what());
    }
}
}

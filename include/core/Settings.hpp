#pragma once
#include <filesystem>
#include <map>
#include <string>

namespace chs {
    struct Settings {
        bool enabled = true;
        std::string selected = "builtin:01_soft_click.ogg";
        float volume = 0.8f;                       // 0..1
        std::map<std::string, std::string> names;  // imported file name -> custom display name

        /// Missing or damaged files give defaults for whatever cannot be read.
        static Settings Load(std::filesystem::path const& file) noexcept;
        /// Writes a temporary file first, then renames it over the old one.
        bool Save(std::filesystem::path const& file) const noexcept;
    };
}

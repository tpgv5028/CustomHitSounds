#include "core/Settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

namespace chs {
Settings Settings::Load(std::filesystem::path const& file) noexcept {
    Settings s;
    try {
        std::ifstream in(file);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto tab = line.find('\t');
            if (tab == std::string::npos) continue;
            auto key = line.substr(0, tab);
            auto value = line.substr(tab + 1);
            if (key == "enabled") {
                s.enabled = value != "0";
            } else if (key == "selected" && !value.empty()) {
                s.selected = value;
            } else if (key == "volume") {
                char* end = nullptr;
                float v = std::strtof(value.c_str(), &end);
                if (end != value.c_str() && std::isfinite(v)) s.volume = std::clamp(v, 0.0f, 1.0f);
            } else if (key == "name") {
                auto second = value.find('\t');
                if (second != std::string::npos) s.names[value.substr(0, second)] = value.substr(second + 1);
            }
        }
    } catch (...) {
    }
    return s;
}

bool Settings::Save(std::filesystem::path const& file) const noexcept {
    try {
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        auto temp = file;
        temp += ".tmp";
        {
            std::ofstream out(temp, std::ios::trunc);
            out << "enabled\t" << (enabled ? 1 : 0) << '\n';
            out << "selected\t" << selected << '\n';
            out << "volume\t" << volume << '\n';
            for (auto const& [fileName, display] : names) out << "name\t" << fileName << '\t' << display << '\n';
            out.flush();
            if (!out) return false;
        }
        std::filesystem::rename(temp, file, ec);
        return !ec;
    } catch (...) {
        return false;
    }
}
}

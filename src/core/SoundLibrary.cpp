#include "core/SoundLibrary.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace fs = std::filesystem;

namespace chs {
namespace {
    std::string Lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
        return s;
    }
    bool IsOgg(fs::path const& p) { return Lower(p.extension().string()) == ".ogg"; }
    bool IsHidden(fs::path const& p) {
        auto n = p.filename().string();
        return n.empty() || n[0] == '.';
    }

    std::string BuiltInName(std::string const& file) {
        static std::map<std::string, std::string> const names{
            {"01_soft_click.ogg", "Soft Future Click"}, {"02_digital_laser.ogg", "Digital Laser"},
            {"03_metallic_impact.ogg", "Metallic Impact"}, {"04_electronic_pop.ogg", "Electronic Pop"},
            {"05_arcade_hit.ogg", "Retro Arcade Hit"}, {"06_energy_burst.ogg", "Energy Burst"},
            {"07_robo_click.ogg", "Robotic Click"}, {"08_deep_impact.ogg", "Deep Sci-Fi Impact"}};
        auto it = names.find(file);
        return it != names.end() ? it->second : fs::path(file).stem().string();
    }
}

SoundLibrary::SoundLibrary(fs::path rootDir) : root(std::move(rootDir)) {}

void SoundLibrary::Open() {
    std::error_code ec;
    fs::create_directories(BuiltInDir(), ec);
    fs::create_directories(UserDir(), ec);
    settings = Settings::Load(root / "settings.cfg");
    Scan();
}

bool SoundLibrary::Scan() {
    std::vector<Sound> found;
    for (bool builtIn : {true, false}) {
        std::vector<Sound> group;
        std::error_code ec;
        fs::directory_iterator it(builtIn ? BuiltInDir() : UserDir(), ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            auto const& path = it->path();
            std::error_code fileError;
            if (!fs::is_regular_file(path, fileError) || !IsOgg(path) || IsHidden(path)) continue;
            auto file = path.filename().string();
            Sound s;
            s.id = (builtIn ? "builtin:" : "user:") + file;
            s.path = path;
            s.builtIn = builtIn;
            s.bytes = fs::file_size(path, fileError);
            s.modified = fs::last_write_time(path, fileError);
            auto custom = settings.names.find(file);
            if (builtIn) s.name = BuiltInName(file);
            else s.name = custom != settings.names.end() ? custom->second : path.stem().string();
            // Reuse the last check if the file has not changed.
            auto old = Find(s.id);
            s.info = (old && old->bytes == s.bytes && old->modified == s.modified) ? old->info : ValidateOgg(path);
            group.push_back(std::move(s));
        }
        std::sort(group.begin(), group.end(), [](Sound const& a, Sound const& b) { return a.id < b.id; });
        found.insert(found.end(), group.begin(), group.end());
    }
    bool changed = !std::equal(found.begin(), found.end(), sounds.begin(), sounds.end(), [](Sound const& a, Sound const& b) {
        return a.id == b.id && a.name == b.name && a.bytes == b.bytes && a.modified == b.modified;
    });
    sounds = std::move(found);
    return changed;
}

Sound const* SoundLibrary::Find(std::string const& id) const {
    for (auto const& s : sounds)
        if (s.id == id) return &s;
    return nullptr;
}

Sound const* SoundLibrary::Selected() const {
    auto s = Find(settings.selected);
    return s && s->info.valid ? s : nullptr;
}

void SoundLibrary::SetEnabled(bool value) {
    settings.enabled = value;
    Save();
}

void SoundLibrary::SetVolume(float value) {
    if (!(value >= 0.0f)) value = 0.0f;
    settings.volume = std::min(value, 1.0f);
    Save();
}

bool SoundLibrary::Select(std::string const& id) {
    auto s = Find(id);
    if (!s || !s->info.valid) return false;
    settings.selected = id;
    Save();
    return true;
}

std::string SoundLibrary::Import(fs::path const& source, std::string& error) {
    if (!IsOgg(source)) {
        error = "Only .ogg files can be imported";
        return "";
    }
    auto info = ValidateOgg(source);
    if (!info.valid) {
        error = info.error;
        return "";
    }
    std::error_code ec;
    fs::create_directories(UserDir(), ec);
    auto stem = source.stem().string();
    if (stem.empty() || stem[0] == '.') stem = "sound";
    std::replace(stem.begin(), stem.end(), '\t', ' ');
    std::replace(stem.begin(), stem.end(), '\n', ' ');
    fs::path target = UserDir() / (stem + ".ogg");
    for (int i = 2; fs::exists(target, ec); i++) target = UserDir() / (stem + " (" + std::to_string(i) + ").ogg");

    auto temp = target;
    temp += ".part";
    fs::copy_file(source, temp, fs::copy_options::overwrite_existing, ec);
    if (!ec) fs::rename(temp, target, ec);
    if (ec) {
        error = "Copy failed: " + ec.message();
        std::error_code ignored;
        fs::remove(temp, ignored);
        return "";
    }
    settings.names.erase(target.filename().string());  // never inherit the name of an older file
    Save();
    Scan();
    return "user:" + target.filename().string();
}

bool SoundLibrary::Rename(std::string const& id, std::string const& newName, std::string& error) {
    auto s = Find(id);
    if (!s) return error = "Sound no longer exists", false;
    if (s->builtIn) return error = "Built-in sounds cannot be renamed", false;

    std::string clean;
    for (unsigned char c : newName)
        if (c >= 32 && c != '<' && c != '>') clean += static_cast<char>(c);  // '<' would be read as rich text
    auto first = clean.find_first_not_of(' ');
    clean = first == std::string::npos ? "" : clean.substr(first, clean.find_last_not_of(' ') - first + 1);
    if (clean.empty()) return error = "Name cannot be empty", false;
    if (clean.size() > 48) return error = "Name is too long (48 characters at most)", false;
    for (auto const& other : sounds)
        if (other.id != id && Lower(other.name) == Lower(clean)) return error = "That name is already used", false;

    settings.names[s->path.filename().string()] = clean;
    Save();
    Scan();
    return true;
}

bool SoundLibrary::Delete(std::string const& id, std::string& error) {
    auto s = Find(id);
    if (!s) return error = "Sound no longer exists", false;
    if (s->builtIn) return error = "Built-in sounds cannot be deleted", false;
    auto path = s->path;
    std::error_code ec;
    if (!fs::remove(path, ec) || ec) return error = "Could not delete the file", false;
    settings.names.erase(path.filename().string());
    if (settings.selected == id) settings.selected = Settings{}.selected;
    Save();
    Scan();
    return true;
}

std::vector<BrowseEntry> SoundLibrary::Browse(fs::path const& directory, std::string& error) {
    std::vector<BrowseEntry> entries;
    error.clear();
    std::error_code ec;
    fs::directory_iterator it(directory, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        auto const& path = it->path();
        if (IsHidden(path)) continue;
        std::error_code typeError;
        bool dir = fs::is_directory(path, typeError);
        if (dir || (fs::is_regular_file(path, typeError) && IsOgg(path)))
            entries.push_back({path.filename().string(), path, dir});
    }
    if (ec) error = "Cannot open this folder: " + ec.message();
    std::sort(entries.begin(), entries.end(), [](BrowseEntry const& a, BrowseEntry const& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return Lower(a.name) < Lower(b.name);
    });
    return entries;
}

std::string SoundLibrary::FileUri(fs::path const& path) {
    std::string out = "file://";
    for (unsigned char c : path.string()) {
        if (std::isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            char hex[4];
            std::snprintf(hex, sizeof hex, "%%%02X", c);
            out += hex;
        }
    }
    return out;
}
}

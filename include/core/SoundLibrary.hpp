#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "core/OggValidator.hpp"
#include "core/Settings.hpp"

namespace chs {
    struct Sound {
        std::string id;    // "builtin:<file>" or "user:<file>"
        std::string name;  // what the menu shows
        std::filesystem::path path;
        bool builtIn = false;
        OggInfo info;
        std::uintmax_t bytes = 0;
        std::filesystem::file_time_type modified{};
    };

    struct BrowseEntry {
        std::string name;
        std::filesystem::path path;
        bool isDirectory = false;
    };

    /// Owns the settings file and the two sound folders. Not thread safe; use from one thread.
    class SoundLibrary {
       public:
        explicit SoundLibrary(std::filesystem::path root);

        /// Creates the folders, loads settings and scans.
        void Open();
        /// Rescans both folders. Returns true if anything changed.
        bool Scan();

        std::vector<Sound> const& Sounds() const { return sounds; }
        Sound const* Find(std::string const& id) const;
        /// The selected sound, or nullptr if it is missing or invalid (the game then keeps its own audio).
        Sound const* Selected() const;
        Settings const& Config() const { return settings; }

        void SetEnabled(bool value);
        void SetVolume(float value);
        bool Select(std::string const& id);

        /// Copies an OGG into the user folder without overwriting. Returns the new id, or "" with `error` set.
        std::string Import(std::filesystem::path const& source, std::string& error);
        bool Rename(std::string const& id, std::string const& newName, std::string& error);
        bool Delete(std::string const& id, std::string& error);

        std::filesystem::path BuiltInDir() const { return root / "BuiltIn"; }
        std::filesystem::path UserDir() const { return root / "Sounds"; }

        /// Folders and .ogg files in a directory, folders first.
        static std::vector<BrowseEntry> Browse(std::filesystem::path const& directory, std::string& error);
        /// file:// address with unsafe characters percent-encoded.
        static std::string FileUri(std::filesystem::path const& path);

       private:
        void Save() { settings.Save(root / "settings.cfg"); }
        std::filesystem::path root;
        Settings settings;
        std::vector<Sound> sounds;
    };
}

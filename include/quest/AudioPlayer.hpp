#pragma once
#include <functional>
#include <string>

#include "UnityEngine/Audio/AudioMixerGroup.hpp"
#include "core/SoundLibrary.hpp"

// Everything here must be called on Unity's main thread.
namespace chs::audio {
    using Done = std::function<void(bool ok, std::string const& error)>;

    /// Loads and decodes a file if needed. `done` may run immediately or a few frames later.
    void Load(std::filesystem::path const& path, Done done = nullptr);
    /// Loads the selected sound so it is ready before the first cut.
    void PreloadSelected();
    /// True only if the mod is on AND the selected sound is decoded. Otherwise the game keeps its own audio.
    bool ShouldReplace();
    void PlayCut();
    void Preview(std::filesystem::path const& path, Done done = nullptr);
    /// Routes our sounds through the same mixer group as the game's cut sounds.
    void SetMixerGroup(UnityEngine::Audio::AudioMixerGroup* group);
}

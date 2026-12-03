#include "quest/AudioPlayer.hpp"

#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <vector>

#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "UnityEngine/AudioClip.hpp"
#include "UnityEngine/AudioSource.hpp"
#include "UnityEngine/AudioType.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/HideFlags.hpp"
#include "UnityEngine/Networking/DownloadHandlerAudioClip.hpp"
#include "UnityEngine/Networking/UnityWebRequest.hpp"
#include "UnityEngine/Networking/UnityWebRequestAsyncOperation.hpp"
#include "UnityEngine/Networking/UnityWebRequestMultimedia.hpp"
#include "UnityEngine/Object.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "quest/Mod.hpp"

using UnityEngine::AudioClip;
using UnityEngine::AudioSource;
using UnityEngine::Networking::UnityWebRequest;

namespace chs::audio {
namespace {
    struct Entry {
        safe_ptr<AudioClip*> clip;
        std::uintmax_t bytes = 0;
        std::filesystem::file_time_type modified{};
        bool loading = false;
        std::string error;
        std::vector<Done> waiting;
    };

    std::map<std::string, std::shared_ptr<Entry>> cache;
    constexpr int kVoices = 8;  // voice 0 is for previews, the rest for cuts
    std::array<UnityW<AudioSource>, kVoices> voices;
    int nextVoice = 1;
    safe_ptr<UnityEngine::Audio::AudioMixerGroup*> mixer;
    std::chrono::steady_clock::time_point lastCut;

    bool EnsureVoices() {
        if (voices[0]) return true;
        auto go = UnityEngine::GameObject::New_ctor("CustomHitSoundsVoices");
        UnityEngine::Object::DontDestroyOnLoad(go);
        for (auto& voice : voices) {
            voice = go->AddComponent<AudioSource*>();
            voice->set_playOnAwake(false);
            voice->set_spatialBlend(0.0f);
        }
        return static_cast<bool>(voices[0]);
    }

    AudioClip* Ready(std::filesystem::path const& path) {
        auto it = cache.find(path.string());
        if (it == cache.end() || it->second->loading || !it->second->clip) return nullptr;
        return it->second->clip.ptr();
    }

    void Play(int index, AudioClip* clip) {
        if (!EnsureVoices()) return;
        auto& voice = voices[index];
        voice->Stop();
        if (mixer) voice->set_outputAudioMixerGroup(mixer.ptr());
        voice->set_clip(clip);
        voice->set_volume(Library().Config().volume);
        voice->Play();
    }

    void Finish(std::shared_ptr<Entry> const& entry, safe_ptr<UnityWebRequest*> const& request) {
        entry->loading = false;
        auto www = request.ptr();
        if (www->get_result().value__ != UnityWebRequest::Result::Success.value__) {
            entry->error = static_cast<std::string>(www->get_error());
        } else {
            AudioClip* clip = UnityEngine::Networking::DownloadHandlerAudioClip::GetContent(www);
            if (clip && clip->get_length() > 0.0f) {
                clip->set_hideFlags(UnityEngine::HideFlags::DontUnloadUnusedAsset);
                entry->clip = clip;
            } else {
                entry->error = "Unity could not decode this file";
            }
        }
        www->Dispose();
        if (!entry->error.empty()) CHS_ERROR("Audio load failed: {}", entry->error);
        auto waiting = std::move(entry->waiting);
        entry->waiting.clear();
        for (auto& done : waiting) done(entry->error.empty(), entry->error);
    }
}

void Load(std::filesystem::path const& path, Done done) {
    std::error_code ec;
    auto bytes = std::filesystem::file_size(path, ec);
    auto modified = std::filesystem::last_write_time(path, ec);
    if (ec) {
        if (done) done(false, "File not found");
        return;
    }

    auto& slot = cache[path.string()];
    bool current = slot && slot->bytes == bytes && slot->modified == modified;
    if (current && slot->loading) {
        if (done) slot->waiting.push_back(std::move(done));
        return;
    }
    if (current && slot->clip) {
        if (done) done(true, "");
        return;
    }
    if (current && !slot->error.empty()) {
        if (done) done(false, slot->error);
        return;
    }

    // Never hand a bad file to the decoder.
    auto info = ValidateOgg(path);
    auto entry = std::make_shared<Entry>();
    entry->bytes = bytes;
    entry->modified = modified;
    slot = entry;
    if (!info.valid) {
        entry->error = info.error;
        if (done) done(false, entry->error);
        return;
    }

    entry->loading = true;
    if (done) entry->waiting.push_back(std::move(done));
    auto www = UnityEngine::Networking::UnityWebRequestMultimedia::GetAudioClip(
        StringW(SoundLibrary::FileUri(path)), UnityEngine::AudioType::OGGVORBIS);
    safe_ptr<UnityWebRequest*> request(www);
    www->SendWebRequest();
    BSML::MainThreadScheduler::ScheduleUntil(
        [request] { return request.ptr()->get_isDone(); },
        [entry, request] { Finish(entry, request); });
}

void PreloadSelected() {
    if (auto sound = Library().Selected()) Load(sound->path);
}

bool ShouldReplace() {
    if (!Library().Config().enabled) return false;
    auto sound = Library().Selected();
    if (!sound) return false;
    if (Ready(sound->path)) return true;
    Load(sound->path);
    return false;
}

void PlayCut() {
    if (!Library().Config().enabled) return;
    auto sound = Library().Selected();
    if (!sound) return;
    auto clip = Ready(sound->path);
    if (!clip) return;
    // Two blocks cut in the very same instant would only double the volume.
    auto now = std::chrono::steady_clock::now();
    if (now - lastCut < std::chrono::milliseconds(8)) return;
    lastCut = now;
    Play(nextVoice, clip);
    nextVoice = nextVoice % (kVoices - 1) + 1;
}

void Preview(std::filesystem::path const& path, Done done) {
    Load(path, [path, done](bool ok, std::string const& error) {
        if (ok)
            if (auto clip = Ready(path)) Play(0, clip);
        if (done) done(ok, error);
    });
}

void SetMixerGroup(UnityEngine::Audio::AudioMixerGroup* group) {
    if (group && !mixer) mixer = group;
}
}

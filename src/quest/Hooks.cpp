// Four hooks. Signatures are from bs-cordl 4503.0.0 (Beat Saber 1.45.3).
#include "GlobalNamespace/MainMenuViewController.hpp"
#include "GlobalNamespace/NoteController.hpp"
#include "GlobalNamespace/NoteCutInfo.hpp"
#include "GlobalNamespace/NoteCutSoundEffect.hpp"
#include "GlobalNamespace/NoteCutSoundEffectManager.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/Saber.hpp"
#include "UnityEngine/AudioClip.hpp"
#include "UnityEngine/AudioSource.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "quest/AudioPlayer.hpp"
#include "quest/Mod.hpp"

namespace {
    bool GoodCut(GlobalNamespace::NoteCutInfo const& info) {
        return info.speedOK && info.directionOK && info.saberTypeOK && !info.wasCutTooSoon;
    }
}

// The game schedules each block's cut sound when the block spawns. Mute that source while we are
// replacing it. The effects are pooled, so mute is written both ways every time.
MAKE_HOOK_MATCH(NoteCutSoundEffect_Init, &GlobalNamespace::NoteCutSoundEffect::Init, void,
                GlobalNamespace::NoteCutSoundEffect* self, UnityEngine::AudioClip* audioClip,
                GlobalNamespace::NoteController* noteController, double noteDSPTime, float aheadTime, float missedTimeOffset,
                float timeToPrevNote, float timeToNextNote, GlobalNamespace::Saber* saber, bool handleWrongSaberTypeAsGood,
                float volumeMultiplier, bool ignoreSaberSpeed, bool ignoreBadCuts) {
    NoteCutSoundEffect_Init(self, audioClip, noteController, noteDSPTime, aheadTime, missedTimeOffset, timeToPrevNote,
                            timeToNextNote, saber, handleWrongSaberTypeAsGood, volumeMultiplier, ignoreSaberSpeed, ignoreBadCuts);
    if (auto source = self->_audioSource) {
        chs::audio::SetMixerGroup(source->get_outputAudioMixerGroup().unsafe_ptr());
        source->set_mute(chs::audio::ShouldReplace());
    }
}

// A bad cut is not a successful slice: let the game's own bad-cut sound be heard.
MAKE_HOOK_MATCH(NoteCutSoundEffect_NoteWasCut, &GlobalNamespace::NoteCutSoundEffect::NoteWasCut, void,
                GlobalNamespace::NoteCutSoundEffect* self, GlobalNamespace::NoteController* noteController,
                ::by_ref<GlobalNamespace::NoteCutInfo const> noteCutInfo) {
    if (self->_noteController.unsafe_ptr() == noteController && !GoodCut(*noteCutInfo))
        if (auto source = self->_audioSource) source->set_mute(false);
    NoteCutSoundEffect_NoteWasCut(self, noteController, noteCutInfo);
}

// The manager sees every cut, including blocks that share one sound effect with a neighbour.
MAKE_HOOK_MATCH(NoteCutSoundEffectManager_HandleNoteWasCut, &GlobalNamespace::NoteCutSoundEffectManager::HandleNoteWasCut, void,
                GlobalNamespace::NoteCutSoundEffectManager* self, GlobalNamespace::NoteController* noteController,
                ::by_ref<GlobalNamespace::NoteCutInfo const> noteCutInfo) {
    GlobalNamespace::NoteCutInfo const& info = *noteCutInfo;
    if (info.noteData && self->IsSupportedNote(info.noteData) && GoodCut(info)) chs::audio::PlayCut();
    NoteCutSoundEffectManager_HandleNoteWasCut(self, noteController, noteCutInfo);
}

// Decode the selected sound while the player is still in the menu.
MAKE_HOOK_MATCH(MainMenuViewController_DidActivate, &GlobalNamespace::MainMenuViewController::DidActivate, void,
                GlobalNamespace::MainMenuViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    MainMenuViewController_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);
    chs::Library().Scan();
    chs::audio::PreloadSelected();
}

void chs::InstallHooks() {
    static constexpr auto logger = Paper::ConstLoggerContext("CustomHitSounds");
    INSTALL_HOOK(logger, NoteCutSoundEffect_Init);
    INSTALL_HOOK(logger, NoteCutSoundEffect_NoteWasCut);
    INSTALL_HOOK(logger, NoteCutSoundEffectManager_HandleNoteWasCut);
    INSTALL_HOOK(logger, MainMenuViewController_DidActivate);
}

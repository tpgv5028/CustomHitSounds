#include <functional>

#include "bsml/shared/BSML.hpp"
#include "quest/Mod.hpp"
#include "quest/SettingsMenu.hpp"
#include "scotland2/shared/loader.hpp"

namespace chs {
SoundLibrary& Library() {
    static SoundLibrary library{kDataDir};
    return library;
}
}

#define CHS_EXPORT extern "C" __attribute__((visibility("default")))

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

CHS_EXPORT void setup(CModInfo* info) noexcept {
    *info = modInfo.to_c();
}

CHS_EXPORT void late_load() noexcept {
    chs::Library().Open();
    BSML::Init();
    BSML::Register::RegisterSettingsMenu(
        "Custom Hit Sounds",
        std::function<void(HMUI::ViewController*, bool, bool, bool)>(chs::menu::DidActivate), false);
    chs::InstallHooks();
    CHS_INFO("Loaded {} ({} sounds)", VERSION, chs::Library().Sounds().size());
}

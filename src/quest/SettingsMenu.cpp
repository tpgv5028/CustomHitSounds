#include "quest/SettingsMenu.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/Backgroundable.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "HMUI/CurvedTextMeshPro.hpp"
#include "HMUI/InputFieldView.hpp"
#include "TMPro/TextMeshProUGUI.hpp"
#include "TMPro/TextOverflowModes.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Component.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/Button.hpp"
#include "UnityEngine/UI/ContentSizeFitter.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"
#include "quest/AudioPlayer.hpp"
#include "quest/Mod.hpp"

namespace chs::menu {
namespace {
    namespace fs = std::filesystem;
    using UnityEngine::Transform;

    constexpr char const* kBlue = "#35D6FF";
    constexpr char const* kPurple = "#B45CFF";
    constexpr char const* kRed = "#FF5C7A";
    constexpr char const* kGrey = "#9AA0B5";
    fs::path const kStorage = "/sdcard";

    UnityW<HMUI::ViewController> view;
    UnityW<UnityEngine::GameObject> container, page;
    bool browsing = false, ticking = false;
    fs::path folder = "/sdcard/Download";
    std::string status, renaming, renameText, deleting;

    void Render();
    /// Rebuild on the next frame, so a button is never destroyed inside its own click.
    void Refresh() {
        BSML::MainThreadScheduler::ScheduleNextFrame([] { Render(); });
    }
    void Say(std::string message) {
        status = std::move(message);
        Refresh();
    }

    std::string Paint(char const* colour, std::string text) {
        std::replace(text.begin(), text.end(), '<', '(');  // file names must not act as rich text
        return std::string("<color=") + colour + ">" + text + "</color>";
    }

    void Size(UnityEngine::Component* component, float width, float height) {
        auto layout = component->GetComponent<UnityEngine::UI::LayoutElement*>();
        if (!layout) layout = component->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
        layout->set_preferredWidth(width);
        layout->set_preferredHeight(height);
    }

    Transform* Row() {
        auto row = BSML::Lite::CreateHorizontalLayoutGroup(page->get_transform());
        row->set_spacing(1.5f);
        row->set_childForceExpandWidth(false);
        Size(row, 90.0f, 8.0f);
        return row->get_transform();
    }

    void Label(Transform* parent, std::string const& text, float width, float size = 3.8f) {
        auto label = BSML::Lite::CreateText(parent, StringW(text), size);
        label->set_enableWordWrapping(false);
        label->set_overflowMode(TMPro::TextOverflowModes::Ellipsis);
        Size(label, width, 6.0f);
    }

    void Button(Transform* parent, std::string const& text, float width, std::function<void()> onClick) {
        auto button = BSML::Lite::CreateUIButton(parent, StringW(text), std::move(onClick));
        BSML::Lite::SetButtonTextSize(button, 3.2f);
        Size(button, width, 7.5f);
    }

    void Heading(std::string const& text) { Label(Row(), Paint(kPurple, text), 88.0f, 4.8f); }

    void PreviewFile(fs::path const& path) {
        audio::Preview(path, [](bool ok, std::string const& error) {
            if (!ok) Say(Paint(kRed, "Cannot play: " + error));
        });
    }

    void SelectSound(std::string const& id) {
        if (!Library().Select(id)) return Say(Paint(kRed, "That sound cannot be used"));
        audio::PreloadSelected();
        Say(Paint(kBlue, "Selected: " + Library().Find(id)->name));
    }

    void SoundRow(Sound const& sound) {
        auto const id = sound.id;
        auto const path = sound.path;
        auto const name = sound.name;
        bool selected = sound.id == Library().Config().selected;
        auto row = Row();

        if (!sound.info.valid) {
            Label(row, Paint(kRed, name + " - " + sound.info.error), sound.builtIn ? 88.0f : 66.0f, 3.2f);
        } else {
            Label(row, selected ? Paint(kBlue, ">> " + name) : name, sound.builtIn ? 56.0f : 34.0f);
            Button(row, "Play", 11.0f, [path] { PreviewFile(path); });
            Button(row, selected ? Paint(kBlue, "SELECTED") : "Select", 17.0f, [id] { SelectSound(id); });
        }
        if (sound.builtIn) return;

        Button(row, "Rename", 13.0f, [id, name] {
            renaming = id;
            renameText = name;
            deleting.clear();
            Refresh();
        });
        // Deleting takes two presses.
        Button(row, deleting == id ? Paint(kRed, "Sure?") : "Delete", 12.0f, [id] {
            if (deleting != id) {
                deleting = id;
                return Refresh();
            }
            deleting.clear();
            std::string error;
            if (!Library().Delete(id, error)) return Say(Paint(kRed, error));
            audio::PreloadSelected();
            Say("Sound deleted");
        });

        if (renaming != id) return;
        auto editor = Row();
        auto field = BSML::Lite::CreateStringSetting(editor, "New name", StringW(name),
                                                     [](StringW value) { renameText = static_cast<std::string>(value); });
        Size(field, 52.0f, 8.0f);
        Button(editor, "Save", 14.0f, [id] {
            std::string error;
            if (!Library().Rename(id, renameText, error)) return Say(Paint(kRed, error));
            renaming.clear();
            Say("Renamed");
        });
        Button(editor, "Cancel", 14.0f, [] {
            renaming.clear();
            Refresh();
        });
    }

    void MainPage() {
        auto const& config = Library().Config();
        Heading("CUSTOM HIT SOUNDS");
        Label(Row(), config.enabled ? Paint(kBlue, "ON - your sound replaces the block hit sound")
                                    : Paint(kGrey, "OFF - original Beat Saber sounds"), 88.0f);
        BSML::Lite::CreateToggle(page->get_transform(), "Custom sounds", config.enabled, [](bool value) {
            Library().SetEnabled(value);
            audio::PreloadSelected();
            Refresh();
        });
        BSML::Lite::CreateSliderSetting(page->get_transform(), "Volume (%)", 5.0f, config.volume * 100.0f, 0.0f, 100.0f, 0.1f,
                                        [](float value) { Library().SetVolume(value / 100.0f); });

        auto selected = Library().Selected();
        if (selected) {
            char details[96];
            std::snprintf(details, sizeof details, "%.2f s, %d Hz, %s, %s", selected->info.seconds, selected->info.sampleRate,
                          selected->info.channels == 1 ? "mono" : "stereo", selected->builtIn ? "built-in" : "imported");
            auto path = selected->path;
            auto row = Row();
            Label(row, Paint(kBlue, selected->name), 68.0f, 4.2f);
            Button(row, "Preview", 18.0f, [path] { PreviewFile(path); });
            Label(Row(), Paint(kGrey, details), 88.0f, 3.0f);
        } else {
            Label(Row(), Paint(kRed, "Selected sound is missing: original sounds are in use"), 88.0f);
        }
        if (!status.empty()) Label(Row(), status, 88.0f, 3.4f);

        auto actions = Row();
        Button(actions, Paint(kBlue, "Import Sounds"), 40.0f, [] {
            browsing = true;
            status.clear();
            Refresh();
        });
        Button(actions, "Refresh", 24.0f, [] {
            Library().Scan();
            audio::PreloadSelected();
            Say("Library refreshed");
        });

        Heading("BUILT-IN");
        for (auto const& sound : Library().Sounds())
            if (sound.builtIn) SoundRow(sound);
        Heading("IMPORTED");
        bool any = false;
        for (auto const& sound : Library().Sounds())
            if (!sound.builtIn) {
                SoundRow(sound);
                any = true;
            }
        if (!any) Label(Row(), Paint(kGrey, "None yet. Use Import Sounds or copy files over USB."), 88.0f, 3.2f);
        Label(Row(), Paint(kGrey, "USB folder: ModData/com.beatgames.beatsaber/Mods/CustomHitSounds/Sounds"), 88.0f, 2.6f);
    }

    void BrowsePage() {
        Heading("IMPORT SOUNDS");
        Label(Row(), Paint(kGrey, folder.string()), 88.0f, 3.0f);
        auto actions = Row();
        Button(actions, "Back", 20.0f, [] {
            browsing = false;
            status.clear();
            Refresh();
        });
        Button(actions, "Up", 16.0f, [] {
            if (folder != kStorage) folder = folder.parent_path();
            Refresh();
        });
        Button(actions, "Downloads", 28.0f, [] {
            folder = kStorage / "Download";
            Refresh();
        });
        Button(actions, "Storage", 22.0f, [] {
            folder = kStorage;
            Refresh();
        });
        if (!status.empty()) Label(Row(), status, 88.0f, 3.4f);

        std::string error;
        auto entries = SoundLibrary::Browse(folder, error);
        if (!error.empty()) Label(Row(), Paint(kRed, error), 88.0f, 3.0f);
        else if (entries.empty()) Label(Row(), Paint(kGrey, "No folders or .ogg files here"), 88.0f);

        int shown = 0;
        for (auto const& entry : entries) {
            if (++shown > 60) {
                Label(Row(), Paint(kGrey, "Only the first 60 entries are shown"), 88.0f, 3.0f);
                break;
            }
            auto const path = entry.path;
            auto row = Row();
            if (entry.isDirectory) {
                Label(row, Paint(kPurple, entry.name + "/"), 66.0f);
                Button(row, "Open", 20.0f, [path] {
                    folder = path;
                    status.clear();
                    Refresh();
                });
            } else {
                Label(row, Paint(kBlue, entry.name), 52.0f);
                Button(row, "Play", 14.0f, [path] { PreviewFile(path); });
                Button(row, "Import", 20.0f, [path] {
                    std::string problem;
                    auto id = Library().Import(path, problem);
                    if (id.empty()) return Say(Paint(kRed, problem));
                    Say(Paint(kBlue, "Imported " + path.filename().string()));
                });
            }
        }
    }

    void Render() {
        if (!container) return;
        if (page) {
            page->SetActive(false);
            UnityEngine::Object::Destroy(page.ptr());
        }
        auto layout = BSML::Lite::CreateVerticalLayoutGroup(container->get_transform());
        layout->set_spacing(0.8f);
        layout->set_childForceExpandHeight(false);
        layout->set_childControlHeight(true);
        page = layout->get_gameObject();
        // Grow as tall as the content. BSML only fits the width, which squashes all rows together.
        page->GetComponent<UnityEngine::UI::ContentSizeFitter*>()->set_verticalFit(
            UnityEngine::UI::ContentSizeFitter::FitMode::PreferredSize);
        auto background = page->AddComponent<BSML::Backgroundable*>();
        background->ApplyBackground("round-rect-panel");
        background->ApplyColor(UnityEngine::Color(0.05f, 0.02f, 0.14f, 0.92f));
        if (browsing) BrowsePage();
        else MainPage();
    }

    /// While the menu is open, look for files copied in over USB every few seconds.
    void Tick() {
        if (!view || !view->get_isActiveAndEnabled()) {
            ticking = false;
            return;
        }
        if (!browsing && renaming.empty() && Library().Scan()) {
            audio::PreloadSelected();
            Render();
        }
        BSML::MainThreadScheduler::ScheduleAfterTime(3.0f, [] { Tick(); });
    }
}

void DidActivate(HMUI::ViewController* self, bool firstActivation, bool, bool) {
    view = self;
    if (firstActivation) container = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
    browsing = false;
    status.clear();
    renaming.clear();
    deleting.clear();
    Library().Scan();
    audio::PreloadSelected();
    Render();
    if (!ticking) {
        ticking = true;
        BSML::MainThreadScheduler::ScheduleAfterTime(3.0f, [] { Tick(); });
    }
}
}

// Host tests for the platform-independent core. Run: bash tests/run_tests.sh
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "core/SoundLibrary.hpp"

namespace fs = std::filesystem;
using namespace chs;

static int failures = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failures++; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static std::string Read(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
static void Write(fs::path const& p, std::string const& data) { std::ofstream(p, std::ios::binary) << data; }

int main(int argc, char** argv) {
    if (argc != 4) return std::puts("usage: test_core <sounds> <fixtures> <workdir>"), 2;
    fs::path sounds = argv[1], fixtures = argv[2], work = argv[3];
    auto root = work / "mod", usb = work / "Download";
    fs::create_directories(root / "BuiltIn");
    fs::create_directories(usb / "sub folder");
    for (auto const& e : fs::directory_iterator(sounds)) fs::copy_file(e.path(), root / "BuiltIn" / e.path().filename());

    SoundLibrary lib(root);
    lib.Open();
    CHECK(fs::is_directory(lib.UserDir()));
    CHECK(lib.Sounds().size() == 8);
    for (auto const& s : lib.Sounds()) CHECK(s.info.valid && s.builtIn);
    CHECK(lib.Selected() && lib.Selected()->name == "Soft Future Click");
    CHECK(lib.Config().enabled);

    // Validation
    auto good = Read(sounds / "02_digital_laser.ogg");
    Write(work / "truncated.ogg", good.substr(0, good.size() - 40));
    auto flipped = good; flipped[flipped.size() - 10] ^= 0x55;
    Write(work / "flipped.ogg", flipped);
    Write(work / "text.ogg", "this is not audio at all, only some text");
    Write(work / "empty.ogg", "");
    Write(work / "trailing.ogg", good + "junk");
    for (auto const* bad : {"truncated.ogg", "flipped.ogg", "text.ogg", "empty.ogg", "trailing.ogg", "missing.ogg"})
        CHECK(!ValidateOgg(work / bad).valid);
    CHECK(ValidateOgg(fixtures / "stereo.ogg").valid);
    CHECK(!ValidateOgg(fixtures / "long.ogg").valid);
    CHECK(ValidateOgg(fixtures / "opus.ogg").error.find("Opus") != std::string::npos);
    CHECK(!ValidateOgg(fixtures / "surround.ogg").valid);
    // Every possible truncation must be rejected without crashing.
    bool allRejected = true;
    for (std::size_t n = 0; n < good.size(); n += 7) {
        Write(work / "cut.ogg", good.substr(0, n));
        allRejected &= !ValidateOgg(work / "cut.ogg").valid;
    }
    CHECK(allRejected);

    // Import
    std::string error;
    Write(usb / "My Hit #1.ogg", good);
    auto id = lib.Import(usb / "My Hit #1.ogg", error);
    CHECK(id == "user:My Hit #1.ogg" && lib.Find(id) && lib.Find(id)->info.valid);
    auto id2 = lib.Import(usb / "My Hit #1.ogg", error);
    CHECK(id2 == "user:My Hit #1 (2).ogg");
    CHECK(lib.Import(work / "text.ogg", error).empty() && !error.empty());
    Write(usb / "song.mp3", good);
    CHECK(lib.Import(usb / "song.mp3", error).empty());
    CHECK(lib.Sounds().size() == 10);

    // Rename
    CHECK(lib.Rename(id, "  Zap <b>\tgun  ", error));
    CHECK(lib.Find(id)->name == "Zap bgun");
    CHECK(!lib.Rename(id2, "zap bgun", error));
    CHECK(!lib.Rename(id2, "   ", error));
    CHECK(!lib.Rename(id2, std::string(60, 'x'), error));
    CHECK(!lib.Rename("builtin:01_soft_click.ogg", "x", error));

    // Selection, volume, persistence across a restart
    CHECK(lib.Select(id));
    lib.SetVolume(0.35f);
    lib.SetEnabled(false);
    {
        SoundLibrary again(root);
        again.Open();
        CHECK(!again.Config().enabled);
        CHECK(again.Config().volume > 0.349f && again.Config().volume < 0.351f);
        CHECK(again.Selected() && again.Selected()->id == id && again.Selected()->name == "Zap bgun");
        CHECK(again.Sounds().size() == 10);
    }
    lib.SetVolume(7.0f);
    CHECK(lib.Config().volume == 1.0f);

    // Files dropped in from outside (the USB route)
    CHECK(!lib.Scan());
    fs::copy_file(fixtures / "stereo.ogg", lib.UserDir() / "from pc.OGG");
    Write(lib.UserDir() / "half copied.ogg", good.substr(0, 1000));
    CHECK(lib.Scan());
    CHECK(lib.Find("user:from pc.OGG") && lib.Find("user:from pc.OGG")->info.valid);
    CHECK(lib.Find("user:half copied.ogg") && !lib.Find("user:half copied.ogg")->info.valid);
    CHECK(!lib.Select("user:half copied.ogg"));
    Write(lib.UserDir() / "half copied.ogg", good);  // copy finishes
    CHECK(lib.Scan() && lib.Find("user:half copied.ogg")->info.valid);

    // Selected file removed from outside: no selection, so the game keeps its own sound
    fs::remove(lib.UserDir() / "My Hit #1.ogg");
    lib.Scan();
    CHECK(lib.Selected() == nullptr);

    // Delete
    CHECK(lib.Select(id2));
    CHECK(lib.Delete(id2, error));
    CHECK(!lib.Find(id2) && lib.Selected() && lib.Selected()->id == "builtin:01_soft_click.ogg");
    CHECK(!lib.Delete("builtin:01_soft_click.ogg", error));
    CHECK(!lib.Delete("user:../settings.cfg", error));
    CHECK(fs::exists(root / "settings.cfg"));

    // Damaged settings file
    Write(root / "settings.cfg", "volume\tnan\nenabled\nselected\t\ngarbage\x01\x02\nvolume\tabc\n");
    auto s = Settings::Load(root / "settings.cfg");
    CHECK(s.enabled && s.volume == 0.8f && s.selected == "builtin:01_soft_click.ogg");

    // File browser and file addresses
    Write(usb / "notes.txt", "x");
    auto entries = SoundLibrary::Browse(usb, error);
    CHECK(error.empty() && entries.size() == 2 && entries[0].isDirectory && entries[1].name == "My Hit #1.ogg");
    SoundLibrary::Browse(work / "nope", error);
    CHECK(!error.empty());
    CHECK(SoundLibrary::FileUri("/sdcard/a b/#1%.ogg") == "file:///sdcard/a%20b/%231%25.ogg");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

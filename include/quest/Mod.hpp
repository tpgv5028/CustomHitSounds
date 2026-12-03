#pragma once
#include "core/SoundLibrary.hpp"
#include "paper2_scotland2/shared/logger.hpp"

#define CHS_INFO(str, ...) Paper::Logger::fmtLogTag<Paper::LogLevel::INF>(str, "CustomHitSounds" __VA_OPT__(, __VA_ARGS__))
#define CHS_ERROR(str, ...) Paper::Logger::fmtLogTag<Paper::LogLevel::ERR>(str, "CustomHitSounds" __VA_OPT__(, __VA_ARGS__))

namespace chs {
    inline constexpr char const* kDataDir = "/sdcard/ModData/com.beatgames.beatsaber/Mods/CustomHitSounds";

    SoundLibrary& Library();
    void InstallHooks();
}

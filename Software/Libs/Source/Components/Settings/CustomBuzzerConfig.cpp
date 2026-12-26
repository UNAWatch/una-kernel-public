/**
 ******************************************************************************
 * @file    CustomBuzzerConfig.cpp
 * @brief   JSON parser, pattern resolver, and local-sound sync for custom
 *          buzzer profiles stored in SharedData.
 ******************************************************************************
 */

#include "Components/Settings/CustomBuzzerConfig.hpp"

#include <cstdio>

#include "SDK/JSON/JsonStreamReader.hpp"

namespace Settings
{

namespace
{

constexpr uint16_t kMinFreqHz = 500;
constexpr uint16_t kMaxFreqHz = 20000;
constexpr uint32_t kMinDurMs  = 20;
constexpr uint32_t kMaxDurMs  = 2000;
constexpr uint8_t  kMaxLevel  = 3;

constexpr const char* kProfileKeys[static_cast<uint8_t>(CustomBuzzerProfile::Count)] = {
    "buttons",
    "alerts",
    "messages",
    "calls",
};

uint32_t clampU32(uint32_t v, uint32_t lo, uint32_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

uint16_t clampU16(uint16_t v, uint16_t lo, uint16_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

} // namespace

bool parseCustomBuzzerJson(const char* buff, size_t len, CustomBuzzerStore& out)
{
    if (buff == nullptr || len == 0) {
        return false;
    }

    SDK::JsonStreamReader r(buff, len);
    if (!r.validate()) {
        return false;
    }

    CustomBuzzerStore parsed{};
    parsed.loaded = true;

    char query[64];
    constexpr uint8_t kCount = static_cast<uint8_t>(CustomBuzzerProfile::Count);

    for (uint8_t i = 0; i < kCount; ++i) {
        const char*          key = kProfileKeys[i];
        CustomBuzzerPattern& dst = parsed.profiles[i];
        dst.enabled    = true;
        dst.notesCount = 0;

        std::snprintf(query, sizeof(query), "%s.en", key);
        r.get(query, dst.enabled);

        uint8_t count = 0;
        for (uint8_t n = 0; n < Interface::IBuzzer::skMaxNotes; ++n) {
            uint32_t t = 0;
            uint8_t  l = 0;
            uint16_t f = 0;

            std::snprintf(query, sizeof(query), "%s.notes[%u].t", key, static_cast<unsigned>(n));
            if (!r.get(query, t)) {
                break;
            }
            std::snprintf(query, sizeof(query), "%s.notes[%u].l", key, static_cast<unsigned>(n));
            r.get(query, l);
            std::snprintf(query, sizeof(query), "%s.notes[%u].f", key, static_cast<unsigned>(n));
            r.get(query, f);

            dst.notes[count].time      = clampU32(t, kMinDurMs, kMaxDurMs);
            dst.notes[count].level     = (l <= kMaxLevel) ? l : kMaxLevel;
            dst.notes[count].frequency = (dst.notes[count].level > 0 && f > 0)
                                             ? clampU16(f, kMinFreqHz, kMaxFreqHz)
                                             : 0;
            ++count;
        }
        dst.notesCount = count;
    }

    out = parsed;
    return true;
}

CustomBuzzerResolve resolveCustomBuzzerPattern(const CustomBuzzerStore& store,
                                               CustomBuzzerProfile      profile,
                                               Interface::IBuzzer::Note outNotes[],
                                               uint8_t&                 outCount)
{
    outCount = 0;
    if (!store.loaded) {
        return CustomBuzzerResolve::UseDefault;
    }

    const uint8_t idx = static_cast<uint8_t>(profile);
    if (idx >= static_cast<uint8_t>(CustomBuzzerProfile::Count)) {
        return CustomBuzzerResolve::UseDefault;
    }

    const CustomBuzzerPattern& pat = store.profiles[idx];
    if (!pat.enabled) {
        return CustomBuzzerResolve::Muted;
    }
    if (pat.notesCount == 0) {
        return CustomBuzzerResolve::UseDefault;
    }

    const uint8_t n = (pat.notesCount <= Interface::IBuzzer::skMaxNotes)
                          ? pat.notesCount
                          : Interface::IBuzzer::skMaxNotes;
    if (outNotes != nullptr) {
        for (uint8_t i = 0; i < n; ++i) {
            outNotes[i] = pat.notes[i];
        }
    }
    outCount = n;
    return CustomBuzzerResolve::PlayCustom;
}

bool syncCustomBuzzerToLocalSound(const CustomBuzzerStore& store,
                                  bool&                    soundButtons,
                                  bool&                    soundMsgCalls,
                                  bool&                    soundAlerts)
{
    if (!store.loaded) {
        return false;
    }

    const bool newButtons  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Buttons)].enabled;
    const bool newAlerts   = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Alerts)].enabled;
    const bool newMsgCalls = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Messages)].enabled ||
                             store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Calls)].enabled;

    const bool changed = (soundButtons != newButtons) ||
                         (soundMsgCalls != newMsgCalls) ||
                         (soundAlerts != newAlerts);
    if (changed) {
        soundButtons  = newButtons;
        soundMsgCalls = newMsgCalls;
        soundAlerts   = newAlerts;
    }
    return changed;
}

} // namespace Settings

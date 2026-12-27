/**
 ******************************************************************************
 * @file    CustomBuzzerConfig.cpp
 * @brief   JSON parser, pattern resolver, and local-sound sync for custom
 *          buzzer profiles stored in SharedData.
 ******************************************************************************
 */

#include "Components/Settings/CustomBuzzerConfig.hpp"

#include <cstdio>
#include <cstring>
#include <limits>

extern "C" {
#include "core_json.h"
}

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

char lowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

bool equalsIgnoreCase(const char* a, const char* b)
{
    if (a == nullptr || b == nullptr) {
        return false;
    }
    while (*a != '\0' && *b != '\0') {
        if (lowerAscii(*a) != lowerAscii(*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

bool parseStrictU32(const char* text, size_t len, uint32_t& out)
{
    if (text == nullptr || len == 0) {
        return false;
    }
    uint64_t acc = 0;
    for (size_t i = 0; i < len; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        acc = (acc * 10u) + static_cast<uint64_t>(c - '0');
        if (acc > std::numeric_limits<uint32_t>::max()) {
            return false;
        }
    }
    out = static_cast<uint32_t>(acc);
    return true;
}

bool searchField(const char* obj, size_t objLen, const char* key,
                 const char*& outVal, size_t& outLen, JSONTypes_t& outType)
{
    return JSON_SearchConst(obj, objLen, key, std::strlen(key),
                            &outVal, &outLen, &outType) == JSONSuccess;
}

bool parseNoteObject(const char* noteObj, size_t noteLen, Interface::IBuzzer::Note& outNote)
{
    const char* val = nullptr;
    size_t      len = 0;
    JSONTypes_t type = JSONInvalid;

    uint32_t t = 0;
    if (!searchField(noteObj, noteLen, "t", val, len, type) ||
        type != JSONNumber || !parseStrictU32(val, len, t) ||
        t < kMinDurMs || t > kMaxDurMs) {
        return false;
    }

    uint32_t l = 0;
    if (!searchField(noteObj, noteLen, "l", val, len, type) ||
        type != JSONNumber || !parseStrictU32(val, len, l) ||
        l > kMaxLevel) {
        return false;
    }

    uint32_t f = 0;
    const bool hasFreq = searchField(noteObj, noteLen, "f", val, len, type);
    if (l == 0) {
        if (hasFreq) {
            if (type != JSONNumber || !parseStrictU32(val, len, f) || f != 0) {
                return false;
            }
        }
        f = 0;
    } else {
        if (!hasFreq || type != JSONNumber || !parseStrictU32(val, len, f)) {
            return false;
        }
        if (f != 0 && (f < kMinFreqHz || f > kMaxFreqHz)) {
            return false;
        }
    }

    outNote.time      = t;
    outNote.level     = static_cast<uint8_t>(l);
    outNote.frequency = static_cast<uint16_t>(f);
    return true;
}

void parseProfileObject(const char* profObj, size_t profLen, CustomBuzzerPattern& dst)
{
    CustomBuzzerPattern candidate{};

    const char* val = nullptr;
    size_t      len = 0;
    JSONTypes_t type = JSONInvalid;

    if (searchField(profObj, profLen, "en", val, len, type)) {
        if (type == JSONTrue) {
            candidate.enabled    = true;
            candidate.hasEnabled = true;
        } else if (type == JSONFalse) {
            candidate.enabled    = false;
            candidate.hasEnabled = true;
        } else {
            return; // Malformed "en" value: fall back cleanly to UseDefault
        }
    }

    if (searchField(profObj, profLen, "notes", val, len, type)) {
        if (type != JSONArray) {
            return; // Malformed "notes" field: fall back cleanly to UseDefault
        }

        const char* notesArr = val;
        const size_t notesLen = len;
        uint8_t count = 0;
        bool hasSoundingNote = false;
        char idxQuery[16];

        for (uint8_t n = 0; n <= Interface::IBuzzer::skMaxNotes; ++n) {
            std::snprintf(idxQuery, sizeof(idxQuery), "[%u]", static_cast<unsigned>(n));
            const char* itemVal = nullptr;
            size_t      itemLen = 0;
            JSONTypes_t itemType = JSONInvalid;
            if (!searchField(notesArr, notesLen, idxQuery, itemVal, itemLen, itemType)) {
                break;
            }
            if (n == Interface::IBuzzer::skMaxNotes || itemType != JSONObject) {
                return; // Over-length array or non-object note entry: fall back to UseDefault
            }

            Interface::IBuzzer::Note note{};
            if (!parseNoteObject(itemVal, itemLen, note)) {
                return; // Out-of-range or malformed note: fall back cleanly to UseDefault
            }
            if (note.level > 0) {
                hasSoundingNote = true;
            }
            candidate.notes[count++] = note;
        }

        // An enabled profile with only silent notes would silently mute alerts;
        // fall back to defaults instead.
        if (candidate.enabled && count > 0 && !hasSoundingNote) {
            return;
        }
        candidate.notesCount = count;
    }

    dst = candidate;
}

} // namespace

bool parseCustomBuzzerJson(const char* buff, size_t len, CustomBuzzerStore& out)
{
    if (buff == nullptr || len == 0) {
        return false;
    }
    if (JSON_Validate(buff, len) != JSONSuccess) {
        return false;
    }

    // Require top-level JSON object.
    size_t first = 0;
    while (first < len && (buff[first] == ' ' || buff[first] == '\t' ||
                           buff[first] == '\n' || buff[first] == '\r')) {
        ++first;
    }
    if (first >= len || buff[first] != '{') {
        return false;
    }

    CustomBuzzerStore parsed{};
    parsed.loaded = true;

    constexpr uint8_t kCount = static_cast<uint8_t>(CustomBuzzerProfile::Count);
    for (uint8_t i = 0; i < kCount; ++i) {
        const char* profVal = nullptr;
        size_t      profLen = 0;
        JSONTypes_t profType = JSONInvalid;
        if (searchField(buff, len, kProfileKeys[i], profVal, profLen, profType) &&
            profType == JSONObject) {
            parseProfileObject(profVal, profLen, parsed.profiles[i]);
        }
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
    if (pat.hasEnabled && !pat.enabled) {
        return CustomBuzzerResolve::Muted;
    }
    if (pat.notesCount == 0) {
        return CustomBuzzerResolve::UseDefault;
    }

    const uint8_t n = (pat.notesCount <= Interface::IBuzzer::skMaxNotes)
                          ? pat.notesCount
                          : Interface::IBuzzer::skMaxNotes;
    bool hasSoundingNote = false;
    for (uint8_t i = 0; i < n; ++i) {
        if (pat.notes[i].level > 0) {
            hasSoundingNote = true;
            break;
        }
    }
    if (!hasSoundingNote) {
        return CustomBuzzerResolve::UseDefault;
    }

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

    const auto& btn  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Buttons)];
    const auto& alr  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Alerts)];
    const auto& msg  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Messages)];
    const auto& call = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Calls)];

    bool newButtons  = soundButtons;
    bool newAlerts   = soundAlerts;
    bool newMsgCalls = soundMsgCalls;

    if (btn.hasEnabled) {
        newButtons = btn.enabled;
    }
    if (alr.hasEnabled) {
        newAlerts = alr.enabled;
    }

    if (msg.hasEnabled && call.hasEnabled) {
        newMsgCalls = msg.enabled || call.enabled;
    } else if (msg.hasEnabled) {
        if (msg.enabled) {
            newMsgCalls = true;
        }
    } else if (call.hasEnabled) {
        if (call.enabled) {
            newMsgCalls = true;
        }
    }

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

void applyLocalSoundEditToCustomBuzzer(CustomBuzzerStore& store,
                                       uint8_t            soundChangedMask,
                                       bool               soundButtons,
                                       bool               soundMsgCalls,
                                       bool               soundAlerts)
{
    if (!store.loaded || soundChangedMask == 0) {
        return;
    }

    if (soundChangedMask & kCustomBuzzerSoundButtons) {
        auto& btn      = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Buttons)];
        btn.hasEnabled = true;
        btn.enabled    = soundButtons;
    }

    if (soundChangedMask & kCustomBuzzerSoundAlerts) {
        auto& alr      = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Alerts)];
        alr.hasEnabled = true;
        alr.enabled    = soundAlerts;
    }

    if (soundChangedMask & kCustomBuzzerSoundMsgCalls) {
        auto& msg       = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Messages)];
        auto& call      = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Calls)];
        msg.hasEnabled  = true;
        msg.enabled     = soundMsgCalls;
        call.hasEnabled = true;
        call.enabled    = soundMsgCalls;
    }
}

void reconcileCustomBuzzerWithLocalSound(CustomBuzzerStore& store,
                                         bool               soundButtons,
                                         bool               soundMsgCalls,
                                         bool               soundAlerts,
                                         uint8_t            soundOverrideMask)
{
    if (!store.loaded) {
        return;
    }

    auto& btn  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Buttons)];
    auto& alr  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Alerts)];
    auto& msg  = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Messages)];
    auto& call = store.profiles[static_cast<uint8_t>(CustomBuzzerProfile::Calls)];

    if (soundOverrideMask & kCustomBuzzerSoundButtons) {
        btn.hasEnabled = true;
        btn.enabled    = soundButtons;
    } else if (btn.hasEnabled) {
        btn.enabled = soundButtons;
    }

    if (soundOverrideMask & kCustomBuzzerSoundAlerts) {
        alr.hasEnabled = true;
        alr.enabled    = soundAlerts;
    } else if (alr.hasEnabled) {
        alr.enabled = soundAlerts;
    }

    if (soundOverrideMask & kCustomBuzzerSoundMsgCalls) {
        msg.hasEnabled  = true;
        msg.enabled     = soundMsgCalls;
        call.hasEnabled = true;
        call.enabled    = soundMsgCalls;
    } else if (!soundMsgCalls) {
        if (msg.hasEnabled) {
            msg.enabled = false;
        }
        if (call.hasEnabled) {
            call.enabled = false;
        }
    } else if (msg.hasEnabled && call.hasEnabled && !msg.enabled && !call.enabled) {
        // Both were explicitly disabled in chimelab.json (which synced
        // soundMsgCalls=false), and the user later enabled Msg & Calls in
        // Settings > Sounds: unmute both so the toggle takes effect across reboots.
        msg.enabled  = true;
        call.enabled = true;
    }
}

bool isCustomBuzzerSharedPath(const char* relativePath)
{
    if (relativePath == nullptr) {
        return false;
    }

    const char* p = relativePath;
    // Skip optional leading "./" segments.
    while (p[0] == '.' && (p[1] == '/' || p[1] == '\\')) {
        p += 2;
        while (*p == '/' || *p == '\\') {
            ++p;
        }
    }

    // Must start with "../" (one parent hop into SharedData).
    if (!(p[0] == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\\'))) {
        return false;
    }
    p += 3;
    while (*p == '/' || *p == '\\') {
        ++p;
    }

    // Match "SharedData" case-insensitively followed by a separator.
    static constexpr const char kSharedDir[] = "shareddata";
    for (size_t i = 0; i < sizeof(kSharedDir) - 1; ++i) {
        if (lowerAscii(p[i]) != kSharedDir[i]) {
            return false;
        }
    }
    p += sizeof(kSharedDir) - 1;
    if (*p != '/' && *p != '\\') {
        return false;
    }

    // Skip redundant separators and "./" segments inside SharedData.
    while (true) {
        while (*p == '/' || *p == '\\') {
            ++p;
        }
        if (p[0] == '.' && (p[1] == '/' || p[1] == '\\')) {
            p += 2;
            continue;
        }
        break;
    }

    // Must be a direct file name (no nested directory separator).
    for (const char* q = p; *q != '\0'; ++q) {
        if (*q == '/' || *q == '\\') {
            return false;
        }
    }

    return equalsIgnoreCase(p, "chimelab.json") ||
           equalsIgnoreCase(p, "chimelab.bak");
}

} // namespace Settings

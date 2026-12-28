/**
 ******************************************************************************
 * @file    NotificationAppList.cpp
 * @brief   Which phone apps may show notifications on the watch.
 ******************************************************************************
 */

// The GUI simulators also build this file (the Notifications screen uses the
// list), with only Libs/Header on their include path; see
// GuiBackendInterface.hpp.
#if !defined(SIMULATOR)
#include "NotificationAppList.hpp"
#else
#include "Components/Shared/NotificationAppList.hpp"
#endif

#include <algorithm>
#include <cctype>

bool NotificationAppList::isAllowed(std::string_view appId) const
{
    if (allApps) {
        return true;
    }
    const App* app = find(normalize(appId, kMaxIdLen));
    return app == nullptr || app->allowed;
}

bool NotificationAppList::recordSeen(std::string_view appId,
                                     std::string_view name,
                                     uint32_t         now)
{
    const std::string id = normalize(appId, kMaxIdLen);
    const std::string nm = normalize(name, kMaxNameLen);
    if (id.empty()) {
        return false;
    }

    if (App* app = findMutable(id)) {
        bool changed = false;
        if (!nm.empty() && app->name != nm) {
            app->name = nm;
            changed = true;
        }
        // Refresh the time only when it has gone stale, or the clock was
        // set back past it, to keep flash writes rare.
        if (now >= app->lastSeen + kSeenResolutionSec || now < app->lastSeen) {
            app->lastSeen = now;
            changed = true;
        }
        return changed;
    }

    if (apps.size() >= kMaxApps) {
        // Make room by dropping the switched-on app seen longest ago: it
        // comes back switched on if it notifies again, so nothing changes
        // for the user. Only if every app is switched off does the one seen
        // longest ago go: it has not even tried to notify for the longest
        // time, and a new app must always get a row the user can switch.
        auto oldest = apps.end();
        auto oldestOff = apps.end();
        for (auto it = apps.begin(); it != apps.end(); ++it) {
            auto& slot = it->allowed ? oldest : oldestOff;
            if (slot == apps.end() || it->lastSeen < slot->lastSeen) {
                slot = it;
            }
        }
        apps.erase(oldest != apps.end() ? oldest : oldestOff);
    }

    App app;
    app.id       = id;
    app.name     = nm;
    app.lastSeen = now;
    app.allowed  = true;
    apps.push_back(std::move(app));
    return true;
}

bool NotificationAppList::setAllowed(std::string_view appId, bool allowed, uint32_t now)
{
    App* app = findMutable(normalize(appId, kMaxIdLen));
    if (app == nullptr && !allowed && recordSeen(appId, {}, now)) {
        app = findMutable(normalize(appId, kMaxIdLen));
    }
    if (app == nullptr || app->allowed == allowed) {
        return false;
    }
    app->allowed = allowed;
    return true;
}

bool NotificationAppList::forget(std::string_view appId)
{
    const std::string id = normalize(appId, kMaxIdLen);
    auto it = std::find_if(apps.begin(), apps.end(),
            [&](const App& a) { return a.id == id; });
    if (it == apps.end()) {
        return false;
    }
    apps.erase(it);
    return true;
}

const NotificationAppList::App* NotificationAppList::find(std::string_view appId) const
{
    auto it = std::find_if(apps.begin(), apps.end(),
            [&](const App& a) { return a.id == appId; });
    return it == apps.end() ? nullptr : &*it;
}

std::vector<NotificationAppList::App> NotificationAppList::sortedByLastSeen() const
{
    std::vector<App> sorted = apps;
    std::sort(sorted.begin(), sorted.end(), [](const App& a, const App& b) {
        if (a.lastSeen != b.lastSeen) {
            return a.lastSeen > b.lastSeen;
        }
        return a.id < b.id;
    });
    return sorted;
}

std::vector<NotificationAppList::App> NotificationAppList::sortedForDisplay(size_t maxCount) const
{
    std::vector<App> shown = sortedByLastSeen();
    if (shown.size() > maxCount) {
        shown.resize(maxCount);     // keep the most recently seen
    }

    // Sort keys worked out once: displayName() builds a string each call.
    struct Keyed {
        std::string key;
        App app;
    };
    std::vector<Keyed> keyed;
    keyed.reserve(shown.size());
    for (App& app : shown) {
        std::string key = displayName(app);
        for (char& c : key) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        keyed.push_back({std::move(key), std::move(app)});
    }
    std::sort(keyed.begin(), keyed.end(), [](const Keyed& a, const Keyed& b) {
        if (a.key != b.key) {
            return a.key < b.key;
        }
        return a.app.id < b.app.id;
    });

    shown.clear();
    for (Keyed& k : keyed) {
        shown.push_back(std::move(k.app));
    }
    return shown;
}

NotificationAppList::App* NotificationAppList::findMutable(std::string_view appId)
{
    return const_cast<App*>(static_cast<const NotificationAppList*>(this)->find(appId));
}

std::string NotificationAppList::normalize(std::string_view s, size_t maxLen)
{
    std::string out;
    out.reserve(std::min(s.size(), maxLen + 1));
    for (char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x20 || c == 0x7F || c == '"' || c == '\\') {
            continue;
        }
        out.push_back(ch);
    }
    if (out.size() > maxLen) {
        // Do not cut a UTF-8 character in half: back up to its first byte.
        size_t len = maxLen;
        while (len > 0 && (static_cast<unsigned char>(out[len]) & 0xC0) == 0x80) {
            --len;
        }
        out.resize(len);
    }
    return out;
}

namespace {

struct KnownApp {
    std::string_view id;
    const char*      name;
};

// Names for common apps, used when the phone sends no app name. Android
// package names and iOS bundle IDs; matched exactly.
constexpr KnownApp kKnownApps[] = {
    // Android system and Google
    {"android",                                   "Android System"},
    {"com.android.systemui",                      "System UI"},
    {"com.android.phone",                         "Phone"},
    {"com.android.server.telecom",                "Phone"},
    {"com.android.dialer",                        "Phone"},
    {"com.google.android.dialer",                 "Phone"},
    {"com.android.mms",                           "Messages"},
    {"com.android.messaging",                     "Messages"},
    {"com.google.android.apps.messaging",         "Messages"},
    {"com.android.vending",                       "Play Store"},
    {"com.android.chrome",                        "Chrome"},
    {"com.google.android.gm",                     "Gmail"},
    {"com.google.android.gms",                    "Play Services"},
    {"com.google.android.googlequicksearchbox",   "Google"},
    {"com.google.android.calendar",               "Calendar"},
    {"com.google.android.deskclock",              "Clock"},
    {"com.google.android.contacts",               "Contacts"},
    {"com.google.android.apps.maps",              "Maps"},
    {"com.google.android.apps.photos",            "Photos"},
    {"com.google.android.apps.docs",              "Drive"},
    {"com.google.android.keep",                   "Keep"},
    {"com.google.android.youtube",                "YouTube"},
    {"com.google.android.apps.youtube.music",     "YouTube Music"},
    {"com.google.android.apps.fitness",           "Fit"},
    {"com.google.android.apps.tachyon",           "Meet"},
    {"com.google.android.apps.dynamite",          "Chat"},
    {"com.google.android.apps.walletnfcrel",      "Wallet"},
    {"com.google.android.apps.nbu.paisa.user",    "Google Pay"},
    // Samsung
    {"com.samsung.android.messaging",             "Messages"},
    {"com.samsung.android.dialer",                "Phone"},
    {"com.samsung.android.incallui",              "Phone"},
    {"com.samsung.android.calendar",              "Calendar"},
    {"com.samsung.android.email.provider",        "Email"},
    {"com.sec.android.app.clockpackage",          "Clock"},
    // Messaging and social
    {"com.whatsapp",                              "WhatsApp"},
    {"com.whatsapp.w4b",                          "WhatsApp Business"},
    {"org.thoughtcrime.securesms",                "Signal"},
    {"org.telegram.messenger",                    "Telegram"},
    {"com.facebook.orca",                         "Messenger"},
    {"com.facebook.katana",                       "Facebook"},
    {"com.instagram.android",                     "Instagram"},
    {"com.snapchat.android",                      "Snapchat"},
    {"com.twitter.android",                       "X"},
    {"com.reddit.frontpage",                      "Reddit"},
    {"com.discord",                               "Discord"},
    {"com.Slack",                                 "Slack"},
    {"com.linkedin.android",                      "LinkedIn"},
    {"com.zhiliaoapp.musically",                  "TikTok"},
    {"com.microsoft.teams",                       "Teams"},
    {"com.microsoft.office.outlook",              "Outlook"},
    {"us.zoom.videomeetings",                     "Zoom"},
    // Other common apps
    {"com.spotify.music",                         "Spotify"},
    {"com.amazon.mShop.android.shopping",         "Amazon"},
    {"com.ubercab",                               "Uber"},
    {"com.venmo",                                 "Venmo"},
    {"com.paypal.android.p2pmobile",              "PayPal"},
    {"com.strava",                                "Strava"},
    {"com.ring.android",                          "Ring"},
    // iOS
    {"com.apple.MobileSMS",                       "Messages"},
    {"com.apple.mobilephone",                     "Phone"},
    {"com.apple.mobilemail",                      "Mail"},
    {"com.apple.mobilecal",                       "Calendar"},
    {"com.apple.reminders",                       "Reminders"},
    {"com.apple.facetime",                        "FaceTime"},
    {"com.apple.mobiletimer",                     "Clock"},
    {"net.whatsapp.WhatsApp",                     "WhatsApp"},
    {"ph.telegra.Telegraph",                      "Telegram"},
    {"com.burbn.instagram",                       "Instagram"},
    {"com.atebits.Tweetie2",                      "X"},
    {"com.tinyspeck.chatlyio",                    "Slack"},
    {"com.google.Gmail",                          "Gmail"},
};

// ID parts that say nothing about which app it is.
bool isGenericPart(std::string_view part)
{
    static constexpr std::string_view kGeneric[] = {
        "com", "org", "net", "io", "co", "app", "apps", "android", "ios",
        "mobile", "client", "free", "pro", "lite", "prod", "release", "main",
    };
    for (std::string_view g : kGeneric) {
        if (part.size() == g.size() &&
            std::equal(part.begin(), part.end(), g.begin(),
                       [](char a, char b) { return std::tolower((unsigned char)a) == b; })) {
            return true;
        }
    }
    return false;
}

} // namespace

const char* NotificationAppList::knownName(std::string_view appId)
{
    for (const KnownApp& k : kKnownApps) {
        if (k.id == appId) {
            return k.name;
        }
    }
    return nullptr;
}

namespace
{
/// An ID's dot-separated parts, empty ones skipped.
std::vector<std::string_view> idParts(std::string_view id)
{
    std::vector<std::string_view> parts;
    for (size_t start = 0; start <= id.size();) {
        size_t dot = id.find('.', start);
        if (dot == std::string_view::npos) {
            dot = id.size();
        }
        if (dot > start) {
            parts.push_back(id.substr(start, dot - start));
        }
        start = dot + 1;
    }
    return parts;
}

std::string capitalised(std::string_view s)
{
    std::string out(s);
    if (!out.empty()) {
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    }
    return out;
}

/// The last bytes of s, at most n, without splitting a UTF-8 character.
std::string utf8Tail(const std::string& s, size_t n)
{
    if (s.size() <= n) {
        return s;
    }
    size_t start = s.size() - n;
    while (start < s.size() && (static_cast<unsigned char>(s[start]) & 0xC0) == 0x80) {
        ++start;
    }
    return s.substr(start);
}

std::string lowered(std::string s)
{
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}
} // namespace

std::string NotificationAppList::displayName(const App& app)
{
    // Some phones answer the name request with the app ID, often cut short
    // ("com.facebook.orca"): that is not a name.
    const bool nameIsId = app.name.find('.') != std::string::npos &&
                          app.id.compare(0, app.name.size(), app.name) == 0;
    if (!app.name.empty() && !nameIsId) {
        return app.name;
    }
    if (const char* known = knownName(app.id)) {
        return known;
    }

    // The ID is a reversed domain, so after the first part ("com", "org",
    // a country code) usually comes the maker or brand, the part a user is
    // most likely to recognise: "com.acme.android.tracker" gives "Acme".
    // Generic parts ("android", "app") are skipped; if nothing
    // else is left, the last part. An ID without dots is used whole.
    const std::vector<std::string_view> parts = idParts(app.id);

    std::string_view pick;
    if (!parts.empty()) {
        pick = parts.back();
        for (size_t i = (parts.size() > 1) ? 1 : 0; i < parts.size(); ++i) {
            if (!isGenericPart(parts[i])) {
                pick = parts[i];
                break;
            }
        }
    }

    return capitalised(pick);
}

std::vector<std::string> NotificationAppList::displayNames(const std::vector<App>& apps,
                                                          size_t maxLen)
{
    static constexpr std::string_view kEllipsis = "\xE2\x80\xA6";   // U+2026
    const std::string ellipsis(kEllipsis);

    // Each name as shown on its own: cut to maxLen, ending in "..." if cut.
    // Names are compared as shown, so two that differ only past the cut are
    // told apart like any other same-named apps.
    auto shortened = [&](const std::string& name) {
        if (name.size() <= maxLen) {
            return name;
        }
        if (maxLen <= kEllipsis.size()) {
            return normalize(name, maxLen);
        }
        return normalize(name, maxLen - kEllipsis.size()) + ellipsis;
    };

    std::vector<std::string> bases;
    std::vector<std::string> shown;
    std::vector<std::string> keys;
    bases.reserve(apps.size());
    shown.reserve(apps.size());
    keys.reserve(apps.size());
    for (const App& app : apps) {
        bases.push_back(displayName(app));
        shown.push_back(shortened(bases.back()));
        keys.push_back(lowered(shown.back()));
    }

    // The part, if any, to add in brackets to each name.
    std::vector<std::string> extra(apps.size());
    for (size_t i = 0; i < apps.size(); ++i) {
        // Where this ID (after "com" and the like) is told apart from each
        // other app of the same name, and the furthest of those, so it is
        // told apart from all of them: "com.acme.tracker.free" next to
        // "com.acme.tracker.pro" and "com.acme.notes" gives "free".
        const std::vector<std::string_view> mine = idParts(apps[i].id);
        const size_t first = (mine.size() > 1) ? 1 : 0;
        bool hasPeer = false;
        size_t differs = 0;
        bool found = false;
        for (size_t j = 0; j < apps.size(); ++j) {
            if (j == i || keys[j] != keys[i]) {
                continue;
            }
            hasPeer = true;
            const std::vector<std::string_view> other = idParts(apps[j].id);
            for (size_t p = first; p < mine.size(); ++p) {
                if (p >= other.size() ||
                    lowered(std::string(other[p])) != lowered(std::string(mine[p]))) {
                    differs = found ? std::max(differs, p) : p;
                    found = true;
                    break;
                }
            }
        }
        if (!hasPeer || !found) {
            continue;   // unique, or its ID is the start of the other's
        }
        // From there, the first part that is not generic ("android"), or
        // failing that the part where it differs.
        std::string_view tell = mine[differs];
        for (size_t p = differs; p < mine.size(); ++p) {
            if (!isGenericPart(mine[p])) {
                tell = mine[p];
                break;
            }
        }
        if (lowered(std::string(tell)) != keys[i]) {
            extra[i] = capitalised(tell);
        }
    }

    // Any still the same as shown (name as cut, then bracketed part): the
    // full ID tells them apart.
    std::vector<std::string> full(apps.size());
    for (size_t i = 0; i < apps.size(); ++i) {
        full[i] = keys[i] + '\n' + lowered(extra[i]);
    }
    for (size_t i = 0; i < apps.size(); ++i) {
        for (size_t j = 0; j < apps.size(); ++j) {
            if (j != i && !extra[i].empty() && full[j] == full[i]) {
                extra[i] = apps[i].id;
                break;
            }
        }
    }

    // Fit each name with a bracketed part into maxLen bytes. First shorten
    // the name ("Averylongna… (Beta)"). If the bracketed part alone is too
    // long, keep the name's first letter and part of the bracketed part:
    // its end, where long IDs that start alike differ ("A… (…qrstuvwxyzabx1)"),
    // or, given keepFrom, the part from there ("A… (…acme.foo.tracker.a…)").
    static constexpr size_t kBrackets = 3;                           // " (" and ")"
    static constexpr size_t kKeepEnd = std::string::npos;
    auto fit = [&](const std::string& name, const std::string& part, size_t keepFrom) {
        if (name.size() + kBrackets + part.size() <= maxLen) {
            return name + " (" + part + ")";
        }
        if (maxLen > kBrackets + part.size() + kEllipsis.size()) {
            return normalize(name, maxLen - kBrackets - part.size() - kEllipsis.size()) +
                   ellipsis + " (" + part + ")";
        }
        const std::string base = normalize(name, 1) + ellipsis;
        const size_t fixed = base.size() + kBrackets;
        if (maxLen < fixed + 2 * kEllipsis.size() + 1) {
            return normalize(base + " (" + part + ")", maxLen);
        }
        const size_t room = maxLen - fixed;
        if (keepFrom == kKeepEnd || keepFrom >= part.size()) {
            return base + " (" + ellipsis + utf8Tail(part, room - kEllipsis.size()) + ")";
        }
        std::string kept = (keepFrom > 0) ? ellipsis : std::string();
        const std::string rest = part.substr(keepFrom);
        if (kept.size() + rest.size() <= room) {
            kept += rest;
        } else {
            kept += normalize(rest, room - kept.size() - kEllipsis.size()) + ellipsis;
        }
        return base + " (" + kept + ")";
    };

    std::vector<std::string> names;
    names.reserve(apps.size());
    for (size_t i = 0; i < apps.size(); ++i) {
        names.push_back(extra[i].empty() ? shown[i] : fit(bases[i], extra[i], kKeepEnd));
    }

    // Where `part` starts to differ from the others, given as the length of
    // the start it shares with them: the dot-separated part before the one
    // holding the difference starts there.
    auto partBefore = [](const std::string& part, size_t differs) {
        const size_t dot = (differs > 0) ? part.rfind('.', differs - 1) : std::string::npos;
        size_t from = (dot == std::string::npos) ? 0 : dot + 1;
        if (from >= 2) {
            const size_t prev = part.rfind('.', from - 2);
            from = (prev == std::string::npos) ? 0 : prev + 1;
        }
        return from;
    };
    // The length of the start two IDs share, case ignored.
    auto shared = [&](const std::string& a, const std::string& b) {
        const std::string x = lowered(a);
        const std::string y = lowered(b);
        size_t d = 0;
        while (d < x.size() && d < y.size() && x[d] == y[d]) {
            ++d;
        }
        return d;
    };

    // Names the shortening left the same (their bracketed parts end alike):
    // keep instead the bracketed part from the start of the dot-separated
    // part before the one where it first differs from the others.
    std::vector<std::string> fitted = names;
    for (size_t i = 0; i < apps.size(); ++i) {
        if (extra[i].empty()) {
            continue;
        }
        size_t differs = std::string::npos;
        for (size_t j = 0; j < apps.size(); ++j) {
            if (j == i || extra[j].empty() || lowered(names[j]) != lowered(names[i])) {
                continue;
            }
            differs = std::min(differs, shared(extra[i], extra[j]));
        }
        if (differs == std::string::npos) {
            continue;
        }
        fitted[i] = fit(bases[i], extra[i], partBefore(extra[i], differs));
    }

    // Last, every label against every other, those without brackets too: an
    // app the phone names "Acme (One)" reads the same as "Acme" from
    // com.acme.one next to com.acme.two. Each label still the same gets its
    // app's full ID in brackets; IDs differ, and fit() keeps the end of a
    // long one, where IDs that start alike differ.
    //
    // A replacement can itself match another label (an app the phone names
    // "Acme (com.acme.one)"), so this repeats until no two are the same. Two
    // full-ID labels still match when fit() cut both IDs alike (long IDs that
    // end alike): those keep the ID from the part before the one where it
    // differs from the IDs it matches, as above, then from the difference
    // itself. Each label goes through these three steps at most once, and
    // each round takes at least one a step further, so this ends within
    // 3 * apps.size() rounds.
    enum class Step : uint8_t { Name, FullId, PartBefore, Difference };
    std::vector<Step> step(apps.size(), Step::Name);
    for (size_t round = 0; round < 3 * apps.size(); ++round) {
        std::vector<size_t> differs(apps.size(), std::string::npos);
        std::vector<bool> same(apps.size(), false);
        for (size_t i = 0; i < apps.size(); ++i) {
            const std::string mine = lowered(fitted[i]);
            for (size_t j = i + 1; j < apps.size(); ++j) {
                if (lowered(fitted[j]) == mine) {
                    same[i] = true;
                    same[j] = true;
                    const size_t d = shared(apps[i].id, apps[j].id);
                    differs[i] = std::min(differs[i], d);
                    differs[j] = std::min(differs[j], d);
                }
            }
        }
        bool any = false;
        for (size_t i = 0; i < apps.size(); ++i) {
            if (!same[i]) {
                continue;
            }
            const std::string& id = apps[i].id;
            switch (step[i]) {
                case Step::Name:
                    fitted[i] = fit(bases[i], id, kKeepEnd);
                    step[i] = Step::FullId;
                    any = true;
                    break;
                case Step::FullId:
                    fitted[i] = fit(bases[i], id, partBefore(id, differs[i]));
                    step[i] = Step::PartBefore;
                    any = true;
                    break;
                case Step::PartBefore:
                    fitted[i] = fit(bases[i], id, differs[i]);
                    step[i] = Step::Difference;
                    any = true;
                    break;
                case Step::Difference:
                    break;
            }
        }
        if (!any) {
            break;
        }
    }
    return fitted;
}

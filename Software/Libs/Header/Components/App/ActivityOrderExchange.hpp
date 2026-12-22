#ifndef ACTIVITY_ORDER_EXCHANGE_HPP
#define ACTIVITY_ORDER_EXCHANGE_HPP

#include "App/AppSorterFreqUse.hpp"
#include <algorithm>
#include <cstring>

namespace App
{

// One outstanding snapshot per bonded companion. A fresh read supersedes
// earlier revisions. Nothing from the request file is replayed on reboot.
class ActivityOrderExchange
{
public:
    using Bytes = std::vector<uint8_t>;
    static constexpr size_t MaxApps = 100;
    static constexpr size_t MaxRequest = 20 + MaxApps * 8;
    enum Status : uint8_t { Ok, Stale, Invalid, SaveFailed, Busy };

    // Both directions begin with AO1, an operation/status and an opaque
    // eight-byte request ID. Integers are little endian, never native structs.
    template<class Save>
    Bytes handle(const Bytes& request, WatchSettingsAppSorting& settings,
                 std::vector<Item>& apps, bool editing, Save save)
    {
        if (request.size() < 12 || request.size() > MaxRequest ||
                std::memcmp(request.data(), "AO1", 3) != 0) {
            return {};
        }
        Bytes reply(request.begin(), request.begin() + 12);
        reply[3] = Invalid;
        const uint8_t op = request[3];
        if (apps.size() > MaxApps || op > 2 ||
                (op == 0 && request.size() != 12) ||
                (op == 1 && request.size() != 20) ||
                (op == 2 && request.size() != 20 && request.size() != 20 + 8 * apps.size())) {
            return reply;
        }

        // The settings store keys scores by name. Refuse ambiguous mappings.
        for (auto it = apps.begin(); it != apps.end(); ++it) {
            if (!it->appId || !it->name[0] || std::any_of(apps.begin(), it, [&](const Item& a) {
                    return a.appId == it->appId || std::strncmp(a.name, it->name, kNameLen) == 0;
                })) {
                return reply;
            }
        }

        if (op != 0) {
            if (editing) {
                reply[3] = Busy;
                return reply;
            }
            if (mSnapshot.empty() ||
                    !std::equal(request.begin()+12, request.begin()+20, mSnapshot.begin()+4) ||
                    !matches(settings, apps)) {
                reply[3] = Stale;
                return reply;
            }
            std::vector<uint64_t> ids;
            for (size_t i = 20; i < request.size(); i += 8) {
                uint64_t id = 0;
                for (unsigned j = 0; j < 8; ++j) {
                    id |= uint64_t(request[i+j]) << (8*j);
                }
                ids.push_back(id);
            }
            // The GUI uses an empty list to toggle. Translate the phone's
            // explicit target only if a mode transition is actually needed.
            if (!ids.empty() || settings.customActivityOrder != (op == 2)) {
                auto candidate = settings;
                if (!SorterFreqUse::changeActivityOrder(candidate, apps, ids)) {
                    return reply;
                }
                if (!save(candidate)) {
                    reply[3] = SaveFailed;
                    return reply;
                }
                settings = std::move(candidate);
                SorterFreqUse(settings.activities).sort(apps, settings.customActivityOrder);
            }
        }
        reply[3] = Ok;
        appendState(reply, settings, apps);
        mSnapshot = reply;
        return reply;
    }

private:
    Bytes mSnapshot;

    static void appendState(Bytes& out, const WatchSettingsAppSorting& settings,
                            const std::vector<Item>& apps)
    {
        out.reserve(14 + apps.size() * (8 + kNameLen));
        out.push_back(settings.customActivityOrder);
        out.push_back(settings.hasSavedActivityOrder);
        for (const auto& app : apps) {
            for (unsigned j = 0; j < 8; ++j) {
                out.push_back(static_cast<uint8_t>(app.appId >> (j * 8)));
            }
            const auto offset = out.size();
            out.resize(offset + kNameLen, 0);
            std::memcpy(out.data() + offset, app.name,
                        std::find(app.name, app.name + kNameLen, '\0') - app.name);
        }
    }

    bool matches(const WatchSettingsAppSorting& settings, const std::vector<Item>& apps) const
    {
        Bytes current;
        appendState(current, settings, apps);
        return std::equal(current.begin(), current.end(), mSnapshot.begin()+12, mSnapshot.end());
    }
};

} // namespace App
#endif

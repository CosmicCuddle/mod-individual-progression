// Behaviour harness for the F14 departure callbacks in
// src/IndividualProgressionF14CurrentCoreLifecycle.cpp.
//
// tests/test_f14_departure_callback_behaviour.py extracts the five real
// callback bodies (before-logout, logout, session disconnect, pre-map-removal,
// session rebind) into f14_departure_callbacks.inc. They are compiled here
// against stand-ins that record every call, so the test checks what each
// callback does and in which order, not how its text looks.
//
// Stand-ins replace BeforeDeparture, Logout, RevokePassViewer,
// LeaveCombatActorMap, GetMarker, EligibleSession, Enter, LoginIssuer and the
// account check. The real departure store is covered separately by
// tests/f14_departure_storage_bridge_test.cpp. One departure call per
// callback is asserted; how many callbacks one logout reaches is reported,
// not claimed to be one.

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#ifndef COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT
#define COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT 0
#endif
#ifndef COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT
#define COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT 0
#endif

using uint64 = std::uint64_t;
using uint32 = std::uint32_t;

namespace
{
    std::vector<std::string> trace;
    int checks = 0;
    int failures = 0;

    void Record(std::string call) { trace.push_back(std::move(call)); }

    struct MapKey { uint32 mapId = 0; uint32 instanceId = 0; };

    struct Map
    {
        uint32 id;
        uint32 instance;
    };

    struct Guid
    {
        uint64 raw = 0;
        uint64 GetRawValue() const { return raw; }
    };

    struct ViewerState
    {
        void InvalidateMap() const { Record("InvalidateMap"); }
        void Leave(uint64 guid, MapKey key) const
        {
            Record("Leave:" + std::to_string(guid) + "@" + std::to_string(key.mapId) + "/" +
                std::to_string(key.instanceId));
        }
        void BindLogin(uint64 guid, uint64 epoch) const
        {
            Record("BindLogin:" + std::to_string(guid) + "#" + std::to_string(epoch));
        }
    };

    struct Marker
    {
        mutable ViewerState state;
    };

    std::string const MarkerKey = "IndividualProgression.F14.CurrentCoreViewerSession";

    struct CustomDataStandIn
    {
        Marker owned;
        template <typename T>
        T* GetDefault(std::string const& key)
        {
            Record(key == MarkerKey ? "GetDefault" : "GetDefault:wrong-key");
            return &owned;
        }
    };

    struct Player
    {
        Guid guid;
        bool inWorld = true;
        Map* map = nullptr;
        CustomDataStandIn CustomData;
        Guid GetGUID() const { return guid; }
        bool IsInWorld() const { return inWorld; }
        Map* GetMap() const { return map; }
    };

    std::string Who(Player const* player)
    {
        return player ? std::to_string(player->guid.raw) : std::string("null");
    }

    // Scenario controls for the stand-ins.
    Marker* scenarioMarker = nullptr;
    bool scenarioEligible = true;
    bool scenarioNormalAccount = true;
    uint64 scenarioEpoch = 7;

    void BeforeDeparture(Player const* player) { Record("BeforeDeparture:" + Who(player)); }
    void Logout(Player const* player) { Record("Logout:" + Who(player)); }
    [[maybe_unused]] void RevokePassViewer(Player const* player) { Record("RevokePassViewer:" + Who(player)); }
    [[maybe_unused]] void LeaveCombatActorMap(Player const* player, Map const* map)
    {
        Record("LeaveCombatActorMap:" + Who(player) + (map ? "" : "@null"));
    }
    Marker const* GetMarker(Player const* player)
    {
        Record("GetMarker:" + Who(player));
        return scenarioMarker;
    }
    bool EligibleSession(Player const* player)
    {
        Record("EligibleSession:" + Who(player));
        return scenarioEligible;
    }
    MapKey Key(Map const* map) { return {map->id, map->instance}; }
    void Enter(Player const* player, Map const* map)
    {
        Record("Enter:" + Who(player) + (map ? "@" + std::to_string(map->id) : std::string("@null")));
    }
    struct Issuer
    {
        uint64 Issue()
        {
            Record("Issue");
            return scenarioEpoch;
        }
    };
    Issuer& LoginIssuer() { static Issuer issuer; return issuer; }
    struct IndividualProgressionStandIn
    {
        bool isNormalAccount(Player const* player) const
        {
            Record("isNormalAccount:" + Who(player));
            return scenarioNormalAccount;
        }
    };
    IndividualProgressionStandIn ipStandIn;
    IndividualProgressionStandIn* sIndividualProgression = &ipStandIn;

    struct Callbacks
    {
#include "f14_departure_callbacks.inc"
    };

    void Expect(char const* name, std::vector<std::string> const& expected)
    {
        ++checks;
        if (trace == expected)
            return;
        ++failures;
        std::printf("FAIL %s\n  expected:", name);
        for (auto const& call : expected)
            std::printf(" %s", call.c_str());
        std::printf("\n  actual:  ");
        for (auto const& call : trace)
            std::printf(" %s", call.c_str());
        std::printf("\n");
    }

    void Check(char const* name, bool ok)
    {
        ++checks;
        if (!ok)
        {
            ++failures;
            std::printf("FAIL %s\n", name);
        }
    }

    int Count(std::string const& prefix)
    {
        int n = 0;
        for (auto const& call : trace)
            n += call.rfind(prefix, 0) == 0;
        return n;
    }

    void Reset()
    {
        trace.clear();
        scenarioMarker = nullptr;
        scenarioEligible = true;
        scenarioNormalAccount = true;
        scenarioEpoch = 7;
    }

    constexpr bool kPassIdentity = COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT >= 1;
    constexpr bool kCombatOwnership = COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT >= 1;

    std::vector<std::string> MapPrefix(std::string const& who, bool nullMap)
    {
        std::vector<std::string> calls;
        if (kCombatOwnership)
            calls.push_back("LeaveCombatActorMap:" + who + (nullMap ? "@null" : ""));
        calls.push_back("BeforeDeparture:" + who);
        calls.push_back("GetMarker:" + who);
        return calls;
    }

    std::vector<std::string> With(std::vector<std::string> calls, std::vector<std::string> const& more)
    {
        calls.insert(calls.end(), more.begin(), more.end());
        return calls;
    }
}

int main()
{
    Callbacks cb;
    Map home{530, 0};
    Map other{571, 3};
    Player p;
    p.guid.raw = 42;
    p.map = &home;
    Marker marker;

    // Before-logout and logout: debt fence, then viewer identity teardown.
    Reset(); cb.OnPlayerBeforeLogout(&p);
    Expect("before-logout routes departure then logout", {"BeforeDeparture:42", "Logout:42"});
    Reset(); cb.OnPlayerLogout(&p);
    Expect("logout routes departure then logout", {"BeforeDeparture:42", "Logout:42"});
    Reset(); cb.OnPlayerBeforeLogout(nullptr);
    Expect("before-logout passes null through to null-safe helpers", {"BeforeDeparture:null", "Logout:null"});
    Reset(); cb.OnPlayerLogout(nullptr);
    Expect("logout passes null through to null-safe helpers", {"BeforeDeparture:null", "Logout:null"});

    // Disconnect: debt fence, pass-token revoke (when built), epoch teardown; no new identity.
    Reset(); cb.OnF14PlayerSessionDisconnected(&p);
    Expect("disconnect fences, revokes pass identity, then logs out",
        kPassIdentity ? std::vector<std::string>{"BeforeDeparture:42", "RevokePassViewer:42", "Logout:42"}
                      : std::vector<std::string>{"BeforeDeparture:42", "Logout:42"});
    Check("disconnect issues no fresh identity",
        Count("Issue") == 0 && Count("BindLogin") == 0 && Count("Enter") == 0 && Count("EligibleSession") == 0);

    // Pre-map-removal: combat leave (when built), debt fence, then map identity.
    Reset(); cb.OnF14BeforePlayerMapRemoval(&home, &p, true);
    Expect("map removal without marker stops after the fence", MapPrefix("42", false));
    Reset(); scenarioMarker = &marker; cb.OnF14BeforePlayerMapRemoval(&home, &p, true);
    Expect("map removal leaves the exact current map", With(MapPrefix("42", false), {"Leave:42@530/0"}));
    Reset(); scenarioMarker = &marker; cb.OnF14BeforePlayerMapRemoval(nullptr, &p, false);
    Expect("map removal with no map invalidates", With(MapPrefix("42", true), {"InvalidateMap"}));
    Reset(); scenarioMarker = &marker; p.inWorld = false; cb.OnF14BeforePlayerMapRemoval(&home, &p, true);
    p.inWorld = true;
    Expect("map removal outside world invalidates", With(MapPrefix("42", false), {"InvalidateMap"}));
    Reset(); scenarioMarker = &marker; cb.OnF14BeforePlayerMapRemoval(&other, &p, true);
    Expect("map removal for another map invalidates", With(MapPrefix("42", false), {"InvalidateMap"}));

    // Rebind: fence and teardown first, then eligibility, then a fresh identity.
    std::vector<std::string> const rebindPrefix{"BeforeDeparture:42", "Logout:42", "EligibleSession:42"};
    Reset(); scenarioEligible = false; cb.OnF14PlayerSessionRebound(&p);
    Expect("rebind of an ineligible session stops after teardown", rebindPrefix);
    Reset(); scenarioNormalAccount = false; cb.OnF14PlayerSessionRebound(&p);
    Expect("rebind of a non-normal account stops after teardown", With(rebindPrefix, {"isNormalAccount:42"}));
    Reset(); scenarioEpoch = 0; cb.OnF14PlayerSessionRebound(&p);
    Expect("rebind with exhausted epochs binds nothing", With(rebindPrefix, {"isNormalAccount:42", "Issue"}));
    Reset(); cb.OnF14PlayerSessionRebound(&p);
    Expect("rebind binds a fresh epoch then enters the current map",
        With(rebindPrefix, {"isNormalAccount:42", "Issue", "GetDefault", "BindLogin:42#7", "Enter:42@530"}));
    Reset(); p.inWorld = false; cb.OnF14PlayerSessionRebound(&p);
    p.inWorld = true;
    Expect("rebind outside world binds but does not enter",
        With(rebindPrefix, {"isNormalAccount:42", "Issue", "GetDefault", "BindLogin:42#7"}));

    // One logout path, in Core order: before-logout, pre-map-removal, logout.
    // Each callback routes one departure, so this path routes three. Whether
    // repeats are harmless is the store's property (its own model), not this.
    Reset(); scenarioMarker = &marker;
    cb.OnPlayerBeforeLogout(&p);
    cb.OnF14BeforePlayerMapRemoval(&home, &p, true);
    cb.OnPlayerLogout(&p);
    Check("one logout path reaches three departure callbacks, one call each", Count("BeforeDeparture:42") == 3);
    Expect("each departure on the logout path precedes that callback's teardown",
        With(With({"BeforeDeparture:42", "Logout:42"}, With(MapPrefix("42", false), {"Leave:42@530/0"})),
            {"BeforeDeparture:42", "Logout:42"}));

    std::printf("f14 departure callbacks (pass identity %s, combat ownership %s): checks=%d failures=%d\n",
        kPassIdentity ? "on" : "off", kCombatOwnership ? "on" : "off", checks, failures);
    return failures == 0 ? 0 : 1;
}

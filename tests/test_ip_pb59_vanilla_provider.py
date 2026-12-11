#!/usr/bin/env python3
"""Exercise the guarded PB59 provider with standalone player/session doubles."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
API = "COSMIC_PB59_AUTOGEAR_PROGRESSION_API"


def guarded_block(file, signature):
    source = (ROOT / "src" / file).read_text(encoding="utf-8")
    pattern = rf"^#if [^\n]+\n[ \t]*{re.escape(signature)}[^\n]*\n.*?^#endif"
    return re.search(pattern, source, re.MULTILINE | re.DOTALL).group()


def program():
    declaration = guarded_block("IndividualProgression.h", "bool TryReadPB59AutoGearProgression(")
    provider = guarded_block("IndividualProgression.cpp", "bool IndividualProgression::TryReadPB59AutoGearProgression(")
    override = guarded_block("IndividualProgressionPlayer.cpp", "bool OnPlayerPB59AutoGearProgression(")
    source = (ROOT / "src/IndividualProgression.cpp").read_text(encoding="utf-8")
    begin = source.index("uint8 IndividualProgression::GetPlayerProgressionFromQuests(")
    raw_reader = source[begin:source.index("\n}\n", begin) + 3]
    return r"""
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <shared_mutex>
#include <type_traits>
#include <unordered_map>

using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
enum : uint8 { PROGRESSION_MOLTEN_CORE = 1, PROGRESSION_NAXX40 = 7, PROGRESSION_WOTLK_TIER_5 = 18 };
enum { QUEST_STATUS_NONE, QUEST_STATUS_REWARDED };

struct Player;
struct WorldSession
{
    Player* owner = nullptr;
    uint32 account = 1;
    bool headless = false, loggingOut = false, logout = false;
    Player* GetPlayer() const { return owner; }
    uint32 GetAccountId() const { return account; }
    bool IsHeadless() const { return headless; }
    bool IsLoggingOut() const { return loggingOut; }
    bool PlayerLogout() const { return logout; }
};

struct Player
{
    WorldSession* session;
    uint32 rewarded = 0;
    uint8 level = 60;
    bool inWorld = true, teleporting = false;
    int effectiveOverride = -1;
    WorldSession* GetSession() const { return session; }
    uint8 GetLevel() const { return level; }
    bool IsInWorld() const { return inWorld; }
    bool IsBeingTeleported() const { return teleporting; }
    int GetQuestStatus(uint32 quest) const {
        return rewarded & (uint32(1) << (quest - 66000)) ? QUEST_STATUS_REWARDED : QUEST_STATUS_NONE;
    }
};

struct IndividualProgression
{
    bool enabled = true;
    int progressionLimit = 0;
    struct AccountMatch { bool excluded = false, bot = false, gm = false; };
    std::unordered_map<uint32, AccountMatch> _accountMatchCache;
    std::shared_mutex _accountMatchLock;
    uint8 GetPlayerProgressionFromQuests(Player* player) const;
    uint8 GetEffectiveProgression(Player* player) {
        return player->effectiveOverride < 0 ? GetPlayerProgressionFromQuests(player) :
            static_cast<uint8>(player->effectiveOverride);
    }
""" + declaration + r"""
};
""" + raw_reader + provider + r"""

struct PlayerScript
{
#if defined(COSMIC_PB59_AUTOGEAR_PROGRESSION_API) && COSMIC_PB59_AUTOGEAR_PROGRESSION_API == 1
    virtual bool OnPlayerPB59AutoGearProgression(Player*, uint8&, uint8&) { return false; }
#endif
};

IndividualProgression* sIndividualProgression;
struct IndividualPlayerProgression : PlayerScript
{
""" + override + r"""
};

template <typename T, typename = void> struct HasProvider : std::false_type {};
template <typename T> struct HasProvider<T, std::void_t<decltype(&T::TryReadPB59AutoGearProgression)>>
    : std::true_type {};

int main()
{
#if defined(COSMIC_PB59_AUTOGEAR_PROGRESSION_API) && COSMIC_PB59_AUTOGEAR_PROGRESSION_API == 1
    static_assert(HasProvider<IndividualProgression>::value);
    WorldSession session;
    Player player{&session};
    session.owner = &player;
    IndividualProgression ip;
    sIndividualProgression = &ip;
    IndividualPlayerProgression script;
    unsigned checks = 0, failures = 0;
    auto check = [&](char const* name, bool expected, uint8 stage = 0, Player* target = nullptr)
    {
        uint8 raw = 99, effective = 100;
        bool result = script.OnPlayerPB59AutoGearProgression(target, raw, effective);
        ++checks;
        if (result != expected || raw != stage || effective != stage)
        {
            ++failures;
            std::printf("FAIL %s (%u, %u, %u)\n", name, unsigned(result), unsigned(raw), unsigned(effective));
        }
    };

    check("missing player", false);
    check("missing account classification", false, 0, &player);
    for (auto account : {IndividualProgression::AccountMatch{true, false, false},
                         IndividualProgression::AccountMatch{false, true, false},
                         IndividualProgression::AccountMatch{false, false, true}})
    {
        ip._accountMatchCache[1] = account;
        check("excluded/bot/GM account", false, 0, &player);
    }
    ip._accountMatchCache[1] = {};
    check("verified stage zero", true, 0, &player);
    player.rewarded = (1U << 1) | (1U << 7);
    check("highest rewarded Vanilla marker", true, 7, &player);
    ip.progressionLimit = 7;
    check("exact configured cap", true, 7, &player);
    ip.progressionLimit = 6;
    check("earned stage above cap stays unavailable", false, 0, &player);
    ip.progressionLimit = 0;
    check("earned marker survives refusal", true, 7, &player);
    for (auto stage : {8U, 18U})
    {
        player.rewarded |= 1U << stage;
        check("unsupported era marker", false, 0, &player);
        player.rewarded &= ~(1U << stage);
    }
    player.effectiveOverride = 6;
    check("raw/effective mismatch", false, 0, &player);
    player.effectiveOverride = -1;
    for (bool* live : {&ip.enabled, &player.inWorld})
    {
        *live = false;
        check("disabled IP or player out of world", false, 0, &player);
        *live = true;
    }
    for (bool* blocked : {&player.teleporting, &session.headless, &session.loggingOut, &session.logout})
    {
        *blocked = true;
        check("unavailable session or teleport", false, 0, &player);
        *blocked = false;
    }
    player.level = 61;
    check("unsupported player level", false, 0, &player);
    player.level = 60;
    session.owner = nullptr;
    check("session attached to another context", false, 0, &player);
    player.session = nullptr;
    check("missing session", false, 0, &player);
    std::printf("PB59 provider: %u checks; %u failures\n", checks, failures);
    return failures ? 1 : 0;
#else
    static_assert(!HasProvider<IndividualProgression>::value);
    return 0;
#endif
}
"""


class VanillaProviderTest(unittest.TestCase):
    def test_read_only_provider_and_optional_api(self):
        compiler = os.environ.get("CXX", "g++")
        with tempfile.TemporaryDirectory(prefix="ip-pb59-provider-") as folder:
            source = Path(folder) / "provider.cpp"
            source.write_text(program(), encoding="utf-8")
            for version in (None, 0, 1, 2):
                with self.subTest(api_version=version):
                    exe = Path(folder) / "provider.exe"
                    cmd = [compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic", "-pthread"]
                    if version is not None:
                        cmd.append(f"-D{API}={version}")
                    build = subprocess.run([*cmd, str(source), "-o", str(exe)], capture_output=True, text=True)
                    self.assertEqual(build.returncode, 0, build.stderr)
                    run = subprocess.run([str(exe)], capture_output=True, text=True)
                    self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                    if version == 1:
                        self.assertIn("22 checks; 0 failures", run.stdout)


if __name__ == "__main__":
    unittest.main()

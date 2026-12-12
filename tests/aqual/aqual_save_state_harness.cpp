// Behavioural harness for the Molten Core Aqual save hooks. tests/test_aqual_save_state.py extracts
// WriteSaveDataMore and ReadSaveDataMore verbatim from src/vanillaScripts/instance_molten_core.cpp
// (save_hooks.inc) and the rune-to-boss table from the same file (molten_core_ids.inc). Only the
// InstanceScript base, Base64 and the config read are stand-ins. No server, DB or config is used.
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
template <class T>
using Optional = std::optional<T>;

#include "AqualQuintessenceSave.h"

namespace Acore::Encoding
{
// RFC 4648 with padding, the alphabet Core's Base64 uses. The hook itself rejects non-canonical text.
struct Base64
{
    static constexpr char Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    static std::string Encode(std::vector<uint8> const& data)
    {
        std::string out;
        for (std::size_t i = 0; i < data.size(); i += 3)
        {
            uint32 chunk = uint32(data[i]) << 16;
            if (i + 1 < data.size())
                chunk |= uint32(data[i + 1]) << 8;
            if (i + 2 < data.size())
                chunk |= data[i + 2];
            out += Alphabet[(chunk >> 18) & 63];
            out += Alphabet[(chunk >> 12) & 63];
            out += i + 1 < data.size() ? Alphabet[(chunk >> 6) & 63] : '=';
            out += i + 2 < data.size() ? Alphabet[chunk & 63] : '=';
        }
        return out;
    }

    static Optional<std::vector<uint8>> Decode(std::string const& text)
    {
        if (text.size() % 4)
            return std::nullopt;
        std::vector<uint8> out;
        for (std::size_t i = 0; i < text.size(); i += 4)
        {
            uint32 chunk = 0;
            unsigned pad = 0;
            for (std::size_t j = 0; j < 4; ++j)
            {
                char const c = text[i + j];
                uint32 value = 0;
                if (c == '=' && i + 4 == text.size() && j >= 2)
                    ++pad;
                else if (pad)
                    return std::nullopt;
                else
                {
                    std::string_view const alphabet(Alphabet);
                    auto const at = alphabet.find(c);
                    if (at == std::string_view::npos)
                        return std::nullopt;
                    value = uint32(at);
                }
                chunk = (chunk << 6) | value;
            }
            out.push_back(uint8(chunk >> 16));
            if (pad < 2)
                out.push_back(uint8(chunk >> 8));
            if (pad < 1)
                out.push_back(uint8(chunk));
        }
        return out;
    }
};
}  // namespace Acore::Encoding

enum EncounterState
{
    NOT_STARTED = 0,
    IN_PROGRESS = 1,
    FAIL = 2,
    DONE = 3,
    SPECIAL = 4
};

#include "molten_core_ids.inc"

namespace
{
bool aqualEnabled = true;
[[maybe_unused]] bool AqualEnabled() { return aqualEnabled; }

struct InstanceScript
{
    std::array<EncounterState, MAX_ENCOUNTER> bosses{};
    EncounterState GetBossState(uint32 id) const { return bosses.at(id); }
    virtual ~InstanceScript() = default;
    virtual void WriteSaveDataMore(std::ostringstream&) {}
    virtual void ReadSaveDataMore(std::istringstream&) {}
};

struct Instance : InstanceScript
{
#include "save_hooks.inc"

    IPAqualQuintessence::Allowances _aqual;
    std::vector<IPAqualQuintessence::CharacterId> _aqualRoster;
    bool _aqualLegacy = false;
    bool _aqualInvalid = false;
};

unsigned checks = 0;
unsigned failures = 0;

void Check(bool condition, char const* what)
{
    ++checks;
    if (condition)
        return;
    ++failures;
    std::cerr << "FAIL: " << what << '\n';
}

std::array<EncounterState, MAX_ENCOUNTER> RunesDefeated(unsigned mask)
{
    std::array<EncounterState, MAX_ENCOUNTER> bosses{};
    for (unsigned i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
        if (mask & (1u << i))
            bosses.at(linkedBossObjData[i].bossId) = DONE;
    return bosses;
}

[[maybe_unused]] std::string Save(Instance& instance, bool enabled)
{
    aqualEnabled = enabled;
    std::ostringstream data;
    instance.WriteSaveDataMore(data);
    return data.str();
}

Instance Load(std::string const& text, std::array<EncounterState, MAX_ENCOUNTER> const& bosses, bool enabled)
{
    aqualEnabled = enabled;
    Instance instance;
    instance.bosses = bosses;
    std::istringstream data(text);
    instance.ReadSaveDataMore(data);
    return instance;
}

bool StartsWith(std::string const& text, char const* prefix) { return text.rfind(prefix, 0) == 0; }

#ifndef IP_SAVE_BASE
// The current hooks. Prints the texts they write, for the base-reader run.
void CurrentHooks()
{
    std::vector<IPAqualQuintessence::CharacterId> const roster{101, 102};
    auto const defeated = RunesDefeated(0x7f);

    Instance aq3;
    aq3.bosses = defeated;
    aq3._aqualRoster = roster;
    Check(aq3._aqual.Freeze(roster), "freeze");
    Check(aq3._aqual.RecordSuccessfulDouse(101, 0, true), "Aqual douse");
    Check(aq3._aqual.RecordEternalDouse(1, true), "Eternal douse");
    std::string const aq3Text = Save(aq3, true);
    Check(StartsWith(aq3Text, "AQ3 2 "), "enabled mixed lockout writes AQ3 mode 2");

    Instance aq2;
    aq2.bosses = defeated;
    aq2._aqualRoster = roster;
    Check(aq2._aqual.Freeze(roster) && aq2._aqual.RecordSuccessfulDouse(102, 2, true), "Aqual-only douse");
    std::string const aq2Text = Save(aq2, true);
    Check(StartsWith(aq2Text, "AQ2 2 "), "enabled Aqual-only lockout writes AQ2 mode 2");

    Instance observed;
    observed._aqualRoster = roster;
    std::string const observedText = Save(observed, true);
    Check(StartsWith(observedText, "AQ2 1 "), "enabled unfrozen roster writes AQ2 mode 1");

    // Enabled round trips keep the ledger.
    Instance const aq3Back = Load(aq3Text, defeated, true);
    Check(aq3Back._aqual.Frozen() && aq3Back._aqual.RuneMask() == 3 && aq3Back._aqual.EternalUses() == 1 &&
              aq3Back._aqual.Remaining(101) == aq3._aqual.Remaining(101) && !aq3Back._aqualInvalid &&
              !aq3Back._aqualLegacy,
          "enabled AQ3 round trip keeps runes, Eternal count and shares");
    Instance aq3Again = aq3Back;
    Check(Save(aq3Again, true) == aq3Text, "enabled AQ3 re-save is byte-identical");
    Instance const aq2Back = Load(aq2Text, defeated, true);
    Check(aq2Back._aqual.Frozen() && aq2Back._aqual.RuneMask() == 4 && aq2Back._aqual.EternalUses() == 0 &&
              !aq2Back._aqualInvalid,
          "enabled AQ2 round trip keeps runes and shares");
    Instance const observedBack = Load(observedText, {}, true);
    Check(!observedBack._aqual.Frozen() && observedBack._aqualRoster == roster && !observedBack._aqualInvalid,
          "enabled AQ2 mode 1 round trip keeps the observed roster");

    // CS01 case: a valid ledger loaded on a disabled server is parsed, but the next save writes
    // legacy mode 0, for AQ3 and AQ2 alike. Re-enabling then gives a legacy lockout.
    for (auto const& [text, bosses, label] :
         {std::tuple{aq3Text, defeated, "AQ3"}, std::tuple{aq2Text, defeated, "AQ2 frozen"},
          std::tuple{observedText, std::array<EncounterState, MAX_ENCOUNTER>{}, "AQ2 observed"}})
    {
        Instance disabled = Load(text, bosses, false);
        Check(!disabled._aqualInvalid && disabled._aqual.Frozen() == (text[4] == '2'),
              "disabled load still parses the ledger");
        std::string const written = Save(disabled, false);
        Check(written == "AQ2 0 ", label);
        Instance reenabled = Load(written, bosses, true);
        Check(reenabled._aqualLegacy && !reenabled._aqual.Frozen() && !reenabled._aqualInvalid,
              "re-enabled after a disabled save: legacy, no ledger");
        Check(Save(reenabled, true) == "AQ2 0 ", "re-enabled legacy lockout stays legacy");
    }

    // Legacy and invalid handling.
    Check(Load("", RunesDefeated(1), true)._aqualLegacy, "untagged progressed lockout is legacy");
    Instance const fresh = Load("", {}, true);
    Check(!fresh._aqualLegacy && !fresh._aqualInvalid, "untagged lockout with no boss done is fresh");
    Check(Load("AQ2 0 ", {}, true)._aqualLegacy, "mode 0 is legacy even with no boss done");
    Instance invalid;
    invalid._aqualInvalid = true;
    std::string const invalidText = Save(invalid, true);
    Check(invalidText == "AQ2 3 " && Load(invalidText, {}, true)._aqualInvalid, "invalid stays invalid");
    Check(Load(aq3Text, RunesDefeated(0x7f & ~2u), true)._aqualInvalid, "AQ3 rune without its boss done is refused");
    Check(Load("AQ3 1 " + aq3Text.substr(6), defeated, true)._aqualInvalid, "AQ3 mode 1 is refused");
    Instance const aq3Legacy = Load("AQ3 0 ", defeated, true);
    Check(aq3Legacy._aqualInvalid && !aq3Legacy._aqualLegacy, "AQ3 mode 0 is refused, not legacy");

    std::cout << "TEXT aq3 " << aq3Text << '\n' << "TEXT aq2 " << aq2Text << '\n';
}
#else
// The IP master hooks, reading texts the current hooks wrote (an older binary after a downgrade).
void BaseReader()
{
    auto const defeated = RunesDefeated(0x7f);
    std::string line, aq3Text, aq2Text;
    while (std::getline(std::cin, line))
    {
        if (StartsWith(line, "TEXT aq3 "))
            aq3Text = line.substr(9);
        if (StartsWith(line, "TEXT aq2 "))
            aq2Text = line.substr(9);
    }
    Check(!aq3Text.empty() && !aq2Text.empty(), "texts from the current hooks");
    Instance const aq3 = Load(aq3Text, defeated, true);
    Check(aq3._aqualInvalid && !aq3._aqual.Frozen(), "base reader refuses AQ3 (downgrade hazard)");
    Instance const aq2 = Load(aq2Text, defeated, true);
    Check(!aq2._aqualInvalid && aq2._aqual.Frozen() && aq2._aqual.RuneMask() == 4, "base reader keeps AQ2");
    Instance const legacy = Load("AQ2 0 ", defeated, true);
    Check(legacy._aqualLegacy && !legacy._aqualInvalid, "base reader takes the disabled save as legacy");
}
#endif
}  // namespace

int main()
{
#ifndef IP_SAVE_BASE
    CurrentHooks();
#else
    BaseReader();
#endif
    std::cerr << "checks=" << checks << " failures=" << failures << '\n';
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

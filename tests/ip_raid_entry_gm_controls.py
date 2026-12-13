"""Negative and neutral controls for packages R and G.

Each control copies src/ and conf/ to a scratch directory, edits the real source
there, re-extracts and runs one harness (GCC or Clang, C++17). A breakage must be
caught (a failed check, a failed build or a refused extraction); a harmless
rewrite must still pass. The repository itself is never modified.

    python3 tests/ip_raid_entry_gm_controls.py
"""

import shutil
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import test_ip_gm_command_behaviour as gm  # noqa: E402
import test_ip_raid_entry_behaviour as raid  # noqa: E402

ROOT = raid.ROOT
ONYXIA = "src/vanillaScripts/instance_onyxias_lair.cpp"
RUNE = "src/naxx40Scripts/custom_gameobjects_40.cpp"
PLAYER = "src/IndividualProgressionPlayer.cpp"
CORE = "src/IndividualProgression.cpp"
COMMANDS = "src/cs_individualProgression.cpp"
POLICY = "src/IndividualProgressionGmCommandAccessPolicy.h"

SET_CLEANUP = ("        if (progressionLevel < currentState)\n        {\n"
               "            CheckProgressionAchievements(target, currentState, progressionLevel);\n        }\n\n")
FLOOR_COMMENT = "        // F14 stage-8 floor durability (default OFF): refuse BEFORE any\n"
BEFORE_TBC = ("        bool const beforeTbc = paidAudit && sIndividualProgression->HasExpansionEntitlement(\n"
              "            target, IndividualProgressionExpansionPolicy::Era::Tbc);\n")
BEFORE_WRATH = ("        bool const beforeWrath = paidAudit && sIndividualProgression->HasExpansionEntitlement(\n"
                "            target, IndividualProgressionExpansionPolicy::Era::Wrath);\n")

# (name, package, expect caught, [(path, old, new, occurrence: 0 = unique, n = n-th)])
CONTROLS = [
    ("vanilla-80: AllowVanillaRaidAccess ignored", "R", True,
     [(CORE, "return AllowVanillaRaidAccess || !isNormalAccount(player)", "return !isNormalAccount(player)", 0)]),
    ("vanilla-80: excluded accounts lose access", "R", True,
     [(CORE, "return AllowVanillaRaidAccess || !isNormalAccount(player) ||", "return AllowVanillaRaidAccess ||", 0)]),
    ("vanilla-80: stage 17 counts as 18", "R", True,
     [(CORE, "hasPassedProgression(player, PROGRESSION_WOTLK_TIER_5);\n}\n\nvoid IndividualProgression::LoadAccountRegexes",
       "hasPassedProgression(player, PROGRESSION_WOTLK_TIER_4);\n}\n\nvoid IndividualProgression::LoadAccountRegexes", 0)]),
    ("hook: Onyxia 40-player bracket widened to 75", "R", True,
     [(PLAYER, "if (player->GetLevel() <= 70) // vanilla version", "if (player->GetLevel() <= 75) // vanilla version", 0)]),
    ("hook: Onyxia key re-checked inside the map", "R", True,
     [(PLAYER, "bool const vanillaVersion = player->GetMapId() != mapid && ", "bool const vanillaVersion = ", 1)]),
    ("hook: excluded accounts skip the Naxx attunement", "R", True,
     [(PLAYER, "if (vanillaVersion && !sIndividualProgression->isAttuned(player))", "if (false)", 0)]),
    ("hook: excluded accounts skip the Onyxia amulet", "R", True,
     [(PLAYER, "if (vanillaVersion && !player->HasItemCount(ITEM_DRAKEFIRE_AMULET))", "if (false)", 0)]),
    ("hook: bot accounts restricted", "R", True,
     [(PLAYER, "player->IsGameMaster() || sIndividualProgression->isBotAccount(player))\n            return true;",
       "player->IsGameMaster())\n            return true;", 0)]),
    ("hook: new Onyxia check outside the Onyxia block", "R", True,
     [(PLAYER, "progressionRules && mapid == MAP_BLACKWING_LAIR", "progressionRules && mapid == MAP_ONYXIAS_LAIR", 0)]),
    ("trigger: level 50 minimum lowered to 40", "R", True,
     [(ONYXIA, "if (player->GetLevel() < 50)\n            {\n                handler.PSendSysMessage(\"You need to be at least level 50.\");",
       "if (player->GetLevel() < 40)\n            {\n                handler.PSendSysMessage(\"You need to be at least level 50.\");", 0)]),
    ("trigger: level 80 without the amulet still enters", "R", True,
     [(ONYXIA, "handler.PSendSysMessage(\"You need to have the Drakefire Amulet in your inventory.\");\n                        return true;",
       "handler.PSendSysMessage(\"You need to have the Drakefire Amulet in your inventory.\");", 0)]),
    ("trigger: group not switched to the 40-player version", "R", True,
     [(ONYXIA, "group->SetRaidDifficulty(RAID_DIFFICULTY_10MAN_HEROIC);", "", 0)]),
    ("rune stone: members brought from any distance", "R", True,
     [(RUNE, "if (player->GetDistance(member) <= 30.0f && member->GetMapId() != 533)", "if (member->GetMapId() != 533)", 0)]),
    ("rune stone: members already inside teleported again", "R", True,
     [(RUNE, "if (player->GetDistance(member) <= 30.0f && member->GetMapId() != 533)", "if (player->GetDistance(member) <= 30.0f)", 0)]),
    ("rune stone: RequireNaxxStrathEntrance inverted", "R", True,
     [(RUNE, "if (sIndividualProgression->requireNaxxStrath && player->GetQuestStatus",
       "if (!sIndividualProgression->requireNaxxStrath && player->GetQuestStatus", 0)]),
    ("rune stone: level 80 without vanilla access", "R", True,
     [(RUNE, "if (player->GetLevel() <= 70 || (player->GetLevel() == 80 && sIndividualProgression->canEnterVanillaRaidAt80(player)))",
       "if (player->GetLevel() <= 70 || player->GetLevel() == 80)", 0)]),
    ("rune stone: members at 71-79 allowed", "R", True,
     [(RUNE, "if (member->GetLevel() > 70 && !(", "if (member->GetLevel() > 80 && !(", 0)]),
    ("rune stone: attunement not required", "R", True,
     [(RUNE, "handler.PSendSysMessage(\"You are not attuned to Naxxramas.\");\n                allowed = false;",
       "handler.PSendSysMessage(\"You are not attuned to Naxxramas.\");", 0)]),
    ("neutral: vanilla-80 clauses reordered", "R", False,
     [(CORE, "return AllowVanillaRaidAccess || !isNormalAccount(player) || hasPassedProgression(player, PROGRESSION_WOTLK_TIER_5);",
       "return hasPassedProgression(player, PROGRESSION_WOTLK_TIER_5) || !isNormalAccount(player) || AllowVanillaRaidAccess;", 0)]),
    ("neutral: unrelated map check added to the hook", "R", False,
     [(PLAYER, "        if (mapid == MAP_ONYXIAS_LAIR)\n",
       "        if (progressionRules && mapid == MAP_ULDUAR && player->GetLevel() < 1)\n            return false;\n"
       "        if (mapid == MAP_ONYXIAS_LAIR)\n", 0)]),
    ("neutral: comments edited in the trigger", "R", False,
     [(ONYXIA, "// teleport player, needed because AC doesn't do this by default", "// teleport the player ourselves", 0)]),

    ("get: players follow the GM lookup", "G", True,
     [(POLICY, "if (!hasSession || gmOrHigher)", "if (!hasSession || gmOrHigher || explicitName || !explicitName)", 0)]),
    ("get: a player's selection honoured", "G", True,
     [(COMMANDS, "            target = issuer;", "            target = PlayerIdentifier::FromTargetOrSelf(handler)->GetConnectedPlayer();", 0)]),
    ("get: paid line shown for bot accounts", "G", True,
     [(COMMANDS, "sIndividualProgression->IsPaidExpansionActive() &&\n            sIndividualProgression->isNormalAccount(target))",
       "sIndividualProgression->IsPaidExpansionActive())", 0)]),
    ("set: stage 11 accepted", "G", True,
     [(COMMANDS, "progressionLevel == 11)", "progressionLevel == 12)", 0)]),
    ("set: floor refusal after the achievement clean-up", "G", True,
     [(COMMANDS, SET_CLEANUP, "", 1), (COMMANDS, FLOOR_COMMENT, SET_CLEANUP + FLOOR_COMMENT, 0)]),
    ("set: achievement of the current stage kept", "G", True,
     [(COMMANDS, "progressionId >= currentState", "progressionId + 1 >= currentState", 0)]),
    ("set: paid warning for an era already owned", "G", True,
     [(POLICY, "((!tbcBefore && tbcAfter) ||", "((tbcBefore || tbcAfter) ||", 0)]),
    ("set: no re-phasing", "G", True,
     [(COMMANDS, "        sIndividualProgression->checkIPPhasing(target, currentArea);\n", "        (void)currentArea;\n", 0)]),
    ("set: selection wins over a supplied name", "G", True,
     [(COMMANDS, "Console has no player session.\n        if (!player)", "Console has no player session.\n        if (true)", 0)]),
    ("setbot: normal accounts overwritten", "G", True,
     [(COMMANDS, "if (!member || sIndividualProgression->isNormalAccount(member))", "if (!member || member == player)", 0)]),
    ("setbot: floor skip ignored", "G", True,
     [(COMMANDS, "++floorSkipped;\n                continue;", "++floorSkipped;", 0)]),
    ("tele: raw stage 13 allowed", "G", True,
     [(COMMANDS, "(progressionLevel < PROGRESSION_TBC_TIER_5)", "(progressionLevel <= PROGRESSION_TBC_TIER_5)", 1)]),
    ("tele: Onyxia without the amulet", "G", True,
     [(COMMANDS, "if (target->HasItemCount(ITEM_DRAKEFIRE_AMULET))", "if (true)", 0)]),
    ("tele: grouped target also switched alone", "G", True,
     [(COMMANDS, "                        group->SetRaidDifficulty(RAID_DIFFICULTY_10MAN_HEROIC);\n                    else\n",
       "                        group->SetRaidDifficulty(RAID_DIFFICULTY_10MAN_HEROIC);\n                    if (true)\n", 1)]),
    ("setrep: Scryers no longer need Honored", "G", True,
     [(COMMANDS, "(factionId == 910 || factionId == 932 || factionId == 934)", "(factionId == 910 || factionId == 932)", 0)]),
    ("setrep: friendly factions shared from neutral", "G", True,
     [(COMMANDS, "player->GetReputationRank(factionId) < REP_FRIENDLY)", "player->GetReputationRank(factionId) < REP_NEUTRAL)", 0)]),
    ("setrep: runs while disabled", "G", True,
     [(COMMANDS, "if (!sIndividualProgression->EnableSetRepCommand)", "if (false)", 0)]),
    ("setrep: Horde lists for every team", "G", True,
     [(COMMANDS, "if (teamId == TEAM_HORDE)", "if (teamId != TEAM_NEUTRAL)", 0)]),
    ("attune: Black Temple refused", "G", True,
     [(COMMANDS, "location != \"bt\" && ", "", 0)]),
    ("neutral: paid audit lookups reordered", "G", False,
     [(COMMANDS, BEFORE_TBC + BEFORE_WRATH, BEFORE_WRATH + BEFORE_TBC, 0)]),
    ("neutral: faction list order changed", "G", False,
     [(COMMANDS, "            59,   // Thorium Brotherhood\n            529,  // Argent Dawn\n",
       "            529,  // Argent Dawn\n            59,   // Thorium Brotherhood\n", 0)]),
    ("neutral: refusal wording changed", "G", False,
     [(COMMANDS, "is not allowed to teleport to |cff00ffff{}|r.", "may not be teleported to |cff00ffff{}|r.", 1)]),
]


def edit(root, path, old, new, occurrence):
    file = root / path
    text = file.read_text()
    count = text.count(old)
    # occurrence 0: the text must be unique; n: the n-th of several.
    assert count == 1 if occurrence == 0 else count >= occurrence, f"{path}: {old[:60]!r} found {count} times"
    at = -1
    for _ in range(max(occurrence, 1)):
        at = text.index(old, at + 1)
    file.write_text(text[:at] + new + text[at + len(old):])


def run(package, root, out):
    module, harness = (raid, raid.HARNESS) if package == "R" else (gm, gm.HARNESS)
    try:
        module.write_includes(root, out)
    except AssertionError as refused:
        return False, f"extraction refused: {str(refused).splitlines()[0]}"
    compiler = raid.compilers()[0]
    code, output = raid.build_and_run(root, harness, out, compiler, "c++17")
    lines = [line for line in output.splitlines() if line.startswith(("FAIL", "BUILD"))]
    return code == 0, (lines[0] if lines else output.strip().splitlines()[-1])[:150]


def main():
    scratch = Path(tempfile.mkdtemp(prefix="ip-raid-gm-controls-"))
    wrong = 0
    try:
        for index, (name, package, expect_caught, edits) in enumerate(CONTROLS, 1):
            root = scratch / f"c{index}"
            for part in ("src", "conf"):
                shutil.copytree(ROOT / part, root / part)
            for path, old, new, occurrence in edits:
                edit(root, path, old, new, occurrence)
            out = root / "out"
            out.mkdir()
            passed, detail = run(package, root, out)
            ok = passed != expect_caught
            wrong += not ok
            verdict = ("caught" if not passed else "MISSED") if expect_caught else ("passes" if passed else "WRONGLY FAILS")
            print(f"{'ok ' if ok else 'BAD'} [{package}] {name}: {verdict} ({detail})")
            shutil.rmtree(root)
    finally:
        shutil.rmtree(scratch)
    print(f"controls={len(CONTROLS)} wrong={wrong}")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())

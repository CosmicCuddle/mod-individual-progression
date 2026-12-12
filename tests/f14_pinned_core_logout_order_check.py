"""Pinned-Core logout hook order for the F14 pre-logout observer (current check).

Carries forward the five Core checks of tests/test_f14_prelogout_epoch_source.py
(lines 63-68), whose module now replays unchanged on its reviewed commit
9af3dbb0. These read only the Core checkout given as the first argument, so
they run against whichever Core is supplied; the workflow supplies the same
Core the historical module pins (CosmicCuddle/azerothcore-wotlk ee13e1ed).

Not a test_*.py module on purpose: without a Core path it cannot run, and it
must never skip. Usage: python3 tests/f14_pinned_core_logout_order_check.py <core>
"""
import pathlib
import sys


def require(ok, message):
    if not ok:
        raise SystemExit("FAIL " + message)


if len(sys.argv) != 2:
    raise SystemExit("usage: f14_pinned_core_logout_order_check.py <pinned Core checkout>; never skip")
core = pathlib.Path(sys.argv[1])
session = (core / "src/server/game/Server/WorldSession.cpp").read_text()
logout = session.split("void WorldSession::LogoutPlayer(bool save, bool redirecting)", 1)[1].split("METRIC_EVENT", 1)[0]
pre = logout.index("sScriptMgr->OnPlayerBeforeLogout(_player);")
late = logout.index("sScriptMgr->OnPlayerLogout(_player);")
require(pre < logout.index("if (!redirecting)") < late, "early hook ordering changed")
require(pre < logout.index("DoLootRelease"), "early hook after loot teardown")
require("if (!redirecting)" in logout[logout.rfind("if (!redirecting)", 0, late):late], "late hook redirect guard missing")
script = (core / "src/server/game/Scripting/ScriptDefines/PlayerScript.cpp").read_text()
require("CALL_ENABLED_HOOKS(PlayerScript, PLAYERHOOK_ON_BEFORE_LOGOUT, script->OnPlayerBeforeLogout(player));" in script, "dispatcher missing")
require("if (enabledHooks.empty())" in script and "enabledHooks.emplace_back(i)" in script, "default hook subscription changed")
print("PASS pinned Core: before-logout hook precedes loot teardown and the redirect guard; late logout hook guarded; dispatcher and default subscription present")

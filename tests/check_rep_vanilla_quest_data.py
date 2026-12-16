#!/usr/bin/env python3
"""Check the versioned REP Vanilla quest evidence table against IP's source SQL.
Read only by default; no SQL executed, no server access, no native compilation."""
import hashlib
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[1]
SQL = ROOT / "data/sql/world/base/vanilla_quest_reputations.sql"
HEADER = ROOT / "src/IndividualProgressionReputationVanillaQuestData.h"
raw = SQL.read_bytes()
# The blob pin is for the repository's original bytes (not a normalized checkout).
assert hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest() == "98e0da725d27f7b169883ec315830d7fbfccb50c", "Review changed provenance source before regenerating"
rx = re.compile(r"^UPDATE quest_template SET RewardFactionOverride1=(-?\d+), RewardFactionOverride2=(-?\d+),RewardFactionOverride3=(-?\d+),RewardFactionOverride4=(-?\d+),RewardFactionOverride5=(-?\d+) WHERE ID=(\d+);$")
rows = {}
for line in raw.decode("utf-8").splitlines():
    match = rx.fullmatch(line)
    if match:
        values = tuple(map(int, match.groups()))
        assert values[5] not in rows
        rows[values[5]] = values[:5]
assert len(rows) == 2946
positive = {k:v for k,v in rows.items() if any(x > 0 for x in v)}
assert len(positive) == 1704
actual = {}
for match in re.finditer(r"^\s*\{(\d+), \{([-\d,]+)\}\},$", HEADER.read_text(), re.M):
    key = int(match[1])
    assert key not in actual
    actual[key] = tuple(map(int, match[2].split(",")))
assert list(actual) == sorted(positive)
assert actual == positive
print("PASS: 2946 source rows, 1704 positive records, exact sorted override table")

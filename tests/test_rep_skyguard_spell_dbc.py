#!/usr/bin/env python3
"""Read-only audit of supplied WotLK Spell.dbc; pass its path explicitly.

Column numbers follow the 234-field SpellEntry layout in the pinned Core.
An exact snapshot regression, not a native visibility or gameplay test.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

# Spell ID: expected name, effect opcodes, aura opcodes, misc values, triggers.
EXPECTED = {
    37411: ("Skettis Corrupted Ghosts", (6, 0, 0), (18, 0, 0), (9, 0, 0), (0, 0, 0)),
    37678: ("Elixir of Shadows", (6, 6, 0), (19, 139, 0), (9, 1034, 0), (0, 0, 0)),
    37509: ("Ghostly Facade", (6, 0, 0), (4, 0, 0), (0, 0, 0), (0, 0, 0)),
    37816: ("Shadowform", (6, 0, 0), (4, 0, 0), (0, 0, 0), (0, 0, 0)),
    33900: ("Shroud of Death", (6, 0, 0), (4, 0, 0), (0, 0, 0), (0, 0, 0)),
    11919: ("Poison Proc", (6, 0, 0), (42, 0, 0), (0, 0, 0), (11918, 0, 0)),
    11918: ("Poison", (6, 0, 0), (3, 0, 0), (0, 0, 0), (0, 0, 0)),
    42247: ("Battle Shout", (6, 0, 0), (99, 0, 0), (0, 0, 0), (0, 0, 0)),
    16592: ("Shadowform", (6, 6, 0), (126, 79, 0), (0, 32, 0), (0, 0, 0)),
    6961: ("Knockdown Proc", (6, 0, 0), (42, 0, 0), (0, 0, 0), (5164, 0, 0)),
    13864: ("Power Word: Fortitude", (6, 0, 0), (29, 0, 0), (2, 0, 0), (0, 0, 0)),
    12544: ("Frost Armor", (6, 6, 0), (22, 42, 0), (1, 0, 0), (0, 6136, 0)),
    34827: ("Water Shield", (6, 6, 0), (4, 42, 0), (0, 0, 0), (0, 34828, 0)),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def audit(path):
    data = Path(path).read_bytes()
    require(len(data) >= 20, "truncated DBC header")
    magic, count, fields, record_size, string_size = struct.unpack_from("<4s4I", data)
    require(magic == b"WDBC" and fields == 234 and record_size == 936,
            "unexpected WotLK Spell.dbc layout")
    end = 20 + count * record_size
    require(len(data) == end + string_size, "DBC length mismatch")
    strings = data[end:]

    def string(offset):
        require(0 <= offset < len(strings), "invalid string offset")
        stop = strings.find(b"\0", offset)
        require(stop >= offset, "unterminated string")
        return strings[offset:stop].decode("utf-8")

    rows = {}
    for row in struct.iter_unpack("<234I", memoryview(data)[20:end]):
        if row[0] not in EXPECTED:
            continue
        require(row[0] not in rows, f"duplicate spell {row[0]}")
        identity = (string(row[136]), row[71:74], row[95:98], row[110:113], row[116:119])
        require(identity == EXPECTED[row[0]], f"unexpected effect fingerprint for {row[0]}: {identity}")
        rows[row[0]] = dict(name=identity[0], effects=identity[1], auras=identity[2],
                           misc=identity[3], triggers=identity[4],
                           base_points_raw=tuple(struct.unpack("<i", struct.pack("<I", v))[0] for v in row[80:83]))
    require(set(rows) == set(EXPECTED), f"missing spells: {set(EXPECTED)-set(rows)}")
    require(rows[37411]["base_points_raw"][0] == 99, "ghost invisibility magnitude changed")
    require(rows[37678]["base_points_raw"][0] == 999, "elixir detection magnitude changed")
    return dict(sha256=hashlib.sha256(data).hexdigest(), records=count, fields=fields,
                record_size=record_size, checked_spells=len(rows), spells=rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("spell_dbc", type=Path)
    args = parser.parse_args()
    print(json.dumps(audit(args.spell_dbc), indent=2, sort_keys=True))

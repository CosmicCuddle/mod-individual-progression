#!/usr/bin/env python3
"""Focused MA2 schema constraints; fresh GitHub-hosted MySQL ONLY.
No certified writer or gameplay proof. No external connection arguments.
"""
import os
from pathlib import Path
import re
import subprocess

assert os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
assert os.environ.get("GITHUB_REPOSITORY") == "CosmicCuddle/azerothcore-wotlk"
assert os.environ.get("GITHUB_REF") == "refs/heads/test/alt-progression-disposable-mysql-20261216"
DB = "ip_natural_schema_harness"
base = ["mysql", "--no-defaults", "--protocol=socket",
        "--socket=/var/run/mysqld/mysqld.sock", "-uroot", "-N", "-B"]
command = ["sudo", *base]
env = dict(os.environ)
env.pop("MYSQL_PWD", None)
env.pop("MYSQL_HOST", None)
env.pop("MYSQL_TCP_PORT", None)
env.pop("MYSQL_UNIX_PORT", None)

def run(sql, db=False):
    return subprocess.run(command + ([DB] if db else []), input=sql,
                          text=True, capture_output=True, env=env, timeout=20)

if run("SELECT 1;").returncode:
    command = base
    env["MYSQL_PWD"] = "root"  # packaged synthetic hosted runner credential

def ok(sql, db=True):
    result = run(sql, db)
    assert result.returncode == 0, result.stderr
    return result.stdout.strip()

def reject(sql, error):
    result = run(sql, True)
    assert result.returncode != 0 and re.search(r"ERROR " + str(error) + r"\b", result.stderr), result.stderr
    print("PASS expected constraint", error, flush=True)

assert ok("SELECT SUBSTRING_INDEX(VERSION(),'.',2);", False) == "8.0"
assert ok("SELECT @@bind_address;", False) == "127.0.0.1"
assert ok("SELECT COUNT(*) FROM information_schema.schemata WHERE schema_name='ip_natural_schema_harness';", False) == "0"
ok("CREATE DATABASE ip_natural_schema_harness CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;", False)
assert ok("SELECT COUNT(*) FROM information_schema.tables WHERE table_schema=DATABASE();") == "0"
schema = Path(__file__).with_name("alt_natural_authority_schema_candidate.sql")
ok(schema.read_text())
assert ok("SELECT COUNT(*) FROM information_schema.tables WHERE table_schema=DATABASE() AND engine='InnoDB';") == "2"

def head(guid, account, revision=1, revoked=0):
    return f"INSERT INTO ip_alt_natural_authority VALUES ({guid},{account},{revision},{revoked});"

def event(guid=71001, account=11, ordinal=1, stage=7, kind=0, event_id=351019,
          version=1, key="0xA101", observed=123):
    return ("INSERT INTO ip_alt_natural_event VALUES "
            f"({guid},{account},{ordinal},{stage},{kind},{event_id},{version},{key},{observed});")

ok(head(71001,11,5))
ok(head(71002,11,1))
ok(event())
ok(event(guid=71002))  # same encounter, separate recipient
ok(event(ordinal=2, stage=13, event_id=25315,key="0xA102"))
reject(head(71001,12),1062)
reject(head(71003,11,0),3819)
reject(head(71003,11,1,2),3819)
reject(head(0,11),3819)
reject(event(guid=71003),1452)
reject(event(account=12,ordinal=3,stage=6,event_id=15727,key="0xA103"),1452)
reject(event(ordinal=1,stage=6,event_id=15727,key="0xA103"),1062)
reject(event(ordinal=3,key="0xA103"),1062)
reject(event(ordinal=3,stage=6,event_id=15727),1062)
reject(event(ordinal=0,stage=6,event_id=15727,key="0xA103"),3819)
reject(event(ordinal=19,stage=6,event_id=15727,key="0xA103"),3819)
reject(event(ordinal=3,stage=0,key="0xA103"),3819)
reject(event(ordinal=3,kind=2,key="0xA103"),3819)
reject(event(ordinal=3,stage=6,event_id=0,key="0xA103"),3819)
reject(event(ordinal=3,stage=6,event_id=15727,version=0,key="0xA103"),3819)
reject(event(ordinal=3,stage=6,event_id=15727,key="''"),3819)
reject(event(ordinal=3,stage=6,event_id=15727,key="0xA103",observed=0),3819)
# Independent authority revision changes without rewriting event ordinals.
ok("UPDATE ip_alt_natural_authority SET revision=6,revoked=1 WHERE character_guid=71001 AND account_id=11 AND revision=5;")
assert ok("SELECT revision,revoked FROM ip_alt_natural_authority WHERE character_guid=71001;") == "6\t1"
assert ok("SELECT ordinal,HEX(origin_key) FROM ip_alt_natural_event WHERE character_guid=71001 ORDER BY ordinal;") == "1\tA101\n2\tA102"
assert ok("SELECT COUNT(*) FROM ip_alt_natural_event;") == "3"
assert ok("SELECT COUNT(*) FROM ip_alt_natural_authority;") == "2"
print("PASS focused natural schema constraints and independent revision/ordinal; synthetic records ONLY", flush=True)
# The hosted runner is discarded. No external database, updater or live cleanup.

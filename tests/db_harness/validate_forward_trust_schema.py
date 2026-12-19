#!/usr/bin/env python3
"""CosmicCuddle: six-table forward trust structural rehearsal only."""
import os
import pathlib
import re
import subprocess

assert os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted"
assert os.environ.get("GITHUB_REPOSITORY")=="CosmicCuddle/azerothcore-wotlk"
assert os.environ.get("GITHUB_REF")=="refs/heads/test/alt-progression-disposable-mysql-20261216"
assert pathlib.Path(__file__).resolve().is_relative_to(pathlib.Path(os.environ["GITHUB_WORKSPACE"]).resolve()/"trust")
schema="ip_forward_trust_harness"
ddl=pathlib.Path(__file__).with_name("alt_forward_trust_schema_candidate.sql").read_text()
names=re.findall(r"^CREATE TABLE (\w+) \(",ddl,re.M)
assert len(names)==len(set(names))==6
subprocess.run(["sudo","systemctl","start","mysql"],check=True)
socket=["--no-defaults","--protocol=socket","--socket=/var/run/mysqld/mysqld.sock","-uroot"]
prefix=["sudo"]
if subprocess.run(prefix+["mysql"]+socket+["-N","-e","SELECT 1"],capture_output=True).returncode:
    prefix=["env","MYSQL_PWD=root"]
def sql(q,db=schema,error=None):
    assert db in (None,schema)
    cmd=prefix+["mysql"]+socket+["--batch","--skip-column-names","--default-character-set=utf8mb4"]+([db] if db else [])
    p=subprocess.run(cmd,input=q,text=True,capture_output=True,timeout=60)
    if error:
        assert p.returncode and re.search(r"ERROR "+str(error)+r"\b",p.stderr),p.stderr
        return ""
    if p.returncode:
        raise RuntimeError(p.stderr)
    return p.stdout.strip()
assert sql("SELECT SUBSTRING_INDEX(VERSION(),'.',2)",None)=="8.0"
assert sql("SELECT @@bind_address",None)=="127.0.0.1"
assert sql("SELECT @@SESSION.foreign_key_checks",None)=="1"
assert "STRICT_TRANS_TABLES" in sql("SELECT @@SESSION.sql_mode",None) or "STRICT_ALL_TABLES" in sql("SELECT @@SESSION.sql_mode",None)
assert sql("SELECT COUNT(*) FROM information_schema.SCHEMATA WHERE SCHEMA_NAME='"+schema+"'",None)=="0"
sql("CREATE DATABASE "+schema+" CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci",None)
assert sql("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()")=="0"
sql(ddl)
assert set(sql("SELECT TABLE_NAME,ENGINE FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()").splitlines())=={n+"\tInnoDB" for n in names}
assert all(sql("SELECT COUNT(*) FROM "+n)=="0" for n in names)
sql("""
INSERT INTO ip_alt_trust_scope(scope_kind,scope_id,account_id,state,revision,natural_revision,allocation_domain,audit_id,reason,changed_at) VALUES
(0,1,0,1,1,0,90,'test-domain-90','synthetic',100),
(1,42,42,1,1,0,NULL,'test-account','synthetic',100),
(2,10,42,1,1,1,NULL,'test-char-a','synthetic',100),
(2,11,42,1,1,1,NULL,'test-char-b','synthetic',100);
""")
gen_cols="generation,character_guid,account_id,policy_version,baseline_version,baseline,commission_audit,commissioned_at,state,revision"
def generation(g,guid,account=42):
    return f"INSERT INTO ip_alt_trust_generation({gen_cols}) VALUES ({g},{guid},{account},1,1,0x0041FF,'fixture-review',100,1,1)"
sql(generation(101,10))
sql(generation(102,11))
sql(generation(103,10),error=1062)
sql(generation(104,10,43),error=1452)
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event")=="0"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_authority")=="0"
occ_cols="sequence_id,allocation_domain,request_key,policy_version,stage,event_kind,event_id,canonical_route,canonical_start,realm_revision,started_at,state,revision"
def occurrence(seq,domain=90,request="request-a",start="fresh-raid-a",stage=7,event=351019,realm=1):
    return f"INSERT INTO ip_alt_trusted_occurrence({occ_cols}) VALUES ({seq},{domain},'{request}',1,{stage},0,{event},77,'{start}',{realm},101,0,1)"
sql(occurrence(201))
sql(occurrence(202),error=1062)
sql(occurrence(202,request="other-request"),error=1062)
attempt_cols="attempt_id,character_guid,account_id,generation,policy_version,allocation_domain,occurrence_sequence,stage,event_kind,event_id,preparation_epoch,generation_revision,realm_revision,account_revision,character_revision,fresh_start,started_at,state,revision"
def attempt(a,guid,gen,seq=201,domain=90,stage=7,event=351019,account=42,realm=1,charrev=1):
    return f"INSERT INTO ip_alt_trusted_attempt({attempt_cols}) VALUES ({a},{guid},{account},{gen},1,{domain},{seq},{stage},0,{event},99,1,{realm},1,{charrev},'verified-fixture-start',102,0,1)"
sql(attempt(301,10,101))
sql(attempt(302,11,102))
sql(attempt(303,10,101),error=1062)
sql(attempt(303,10,102),error=1452)
sql(attempt(303,10,101,event=25315),error=1452)
assert sql("SELECT COUNT(*) FROM ip_alt_trusted_attempt WHERE allocation_domain=90 AND occurrence_sequence=201")=="2"
assert sql("UPDATE ip_alt_trusted_occurrence SET state=1,revision=2,terminal_at=103,completion_proof=0x0042FF WHERE sequence_id=201 AND state=0 AND revision=1; SELECT ROW_COUNT()")=="1"
assert sql("UPDATE ip_alt_trusted_occurrence SET state=1,revision=2,terminal_at=103,completion_proof=0x0042FF WHERE sequence_id=201 AND state=0 AND revision=1; SELECT ROW_COUNT()")=="0"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event")=="0"
sql("UPDATE ip_alt_trusted_attempt SET state=1,revision=2,credit_proof=0x0043FF,credited_at=104 WHERE attempt_id IN (301,302)")
def event(a,guid,gen,seq=201,domain=90,stage=7,eid=351019,ordinal=1,key=None):
    key=key or (b"IPN1"+domain.to_bytes(8,"big")+seq.to_bytes(8,"big")+bytes((0,stage))+eid.to_bytes(4,"big")).hex()
    return f"INSERT INTO ip_alt_natural_event VALUES ({guid},42,{gen},{ordinal},{stage},0,{eid},1,0x{key},104,{a},{domain},{seq})"
head="INSERT INTO ip_alt_natural_authority(character_guid,account_id,generation,revision,revoked) VALUES (10,42,101,2,0)"
# Rollback a synthetic atomic recipient settlement; no authority may leak.
settle="UPDATE ip_alt_trusted_attempt SET state=2,revision=3,terminal_at=105 WHERE attempt_id=301 AND state=1 AND revision=2;"
advance="UPDATE ip_alt_trust_scope SET natural_revision=2 WHERE scope_kind=2 AND scope_id=10 AND natural_revision=1;"
sql("START TRANSACTION;"+settle+head+";"+event(301,10,101)+";"+advance+"ROLLBACK;")
assert sql("SELECT state FROM ip_alt_trusted_attempt WHERE attempt_id=301")=="1"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event")=="0"
assert sql("SELECT natural_revision FROM ip_alt_trust_scope WHERE scope_kind=2 AND scope_id=10")=="1"
sql("START TRANSACTION;"+settle+head+";"+event(301,10,101)+";"+advance+"COMMIT;")
assert sql("SELECT state FROM ip_alt_trusted_attempt WHERE attempt_id=301")=="2"
assert sql("SELECT state FROM ip_alt_trusted_attempt WHERE attempt_id=302")=="1"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event")=="1"
sql("INSERT INTO ip_alt_natural_authority(character_guid,account_id,generation,revision,revoked) VALUES (11,42,102,2,0)")
sql(event(302,11,102,key="00"*26),error=3819)
sql(event(301,11,102),error=1452)
sql("START TRANSACTION; UPDATE ip_alt_trusted_attempt SET state=2,revision=3,terminal_at=105 WHERE attempt_id=302 AND state=1 AND revision=2;"+event(302,11,102)+"; UPDATE ip_alt_trust_scope SET natural_revision=2 WHERE scope_kind=2 AND scope_id=11; COMMIT;")
assert sql("SELECT COUNT(DISTINCT origin_key),COUNT(*) FROM ip_alt_natural_event")=="1\t2"
# Terminal revoke, close, explicit fresh generation; retain old event and audit.
sql("""START TRANSACTION;
UPDATE ip_alt_natural_authority SET revoked=1,revision=3,revoked_at=106,revoke_audit='fixture-revoke' WHERE character_guid=10 AND generation=101 AND revoked=0 AND revision=2;
UPDATE ip_alt_trust_generation SET state=0,revision=2,suspended_at=106,suspend_audit='fixture-suspend' WHERE generation=101 AND state=1 AND revision=1;
UPDATE ip_alt_trust_scope SET state=0,revision=2,natural_revision=3,audit_id='fixture-suspend',reason='fixture-intervention',changed_at=106 WHERE scope_kind=2 AND scope_id=10 AND revision=1;
COMMIT;""")
sql(generation(103,10),error=1062)
sql("UPDATE ip_alt_trust_generation SET state=2,revision=3,closed_at=107,close_audit='fixture-close' WHERE generation=101 AND state=0 AND revision=2")
# Synthetic explicit resume after audited review. No old head reactivation.
sql("UPDATE ip_alt_trust_scope SET state=1,revision=3,natural_revision=4,audit_id='fixture-review-new',reason='fixture-fresh-only',changed_at=108 WHERE scope_kind=2 AND scope_id=10 AND revision=2")
sql(generation(103,10).replace(",100,1,1)",",108,1,1)"))
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event WHERE character_guid=10 AND generation=103")=="0"
assert sql("SELECT revoked FROM ip_alt_natural_authority WHERE character_guid=10 AND generation=101")=="1"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event WHERE character_guid=10 AND generation=101")=="1"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_authority WHERE character_guid=11 AND revoked=0")=="1"
# Exact global-origin unique index across generations, not just current head.
assert sql("SELECT GROUP_CONCAT(COLUMN_NAME ORDER BY SEQ_IN_INDEX) FROM information_schema.STATISTICS WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME='ip_alt_natural_event' AND INDEX_NAME='natural_origin' AND NON_UNIQUE=0")=="character_guid,origin_version,origin_key"
sql(attempt(303,10,103,charrev=3),error=1062)
# Simulate controlled restore: old proof bound to domain/revision becomes stale.
# External registry uniqueness and operator compliance remain operational gates.
sql("UPDATE ip_alt_trust_scope SET state=0,revision=2,audit_id='fixture-restore',reason='fixture-stopped',changed_at=109 WHERE scope_kind=0 AND scope_id=1 AND state=1 AND revision=1")
assert sql("SELECT COUNT(*) FROM ip_alt_trust_scope WHERE scope_kind=0 AND state=1 AND allocation_domain=90 AND revision=1")=="0"
sql("UPDATE ip_alt_trust_scope SET state=1,revision=3,allocation_domain=91,audit_id='fixture-external-domain-91',reason='fixture-reviewed-restore',changed_at=110 WHERE scope_kind=0 AND scope_id=1 AND state=0 AND revision=2")
assert sql("SELECT COUNT(*) FROM ip_alt_trust_scope WHERE scope_kind=0 AND state=1 AND allocation_domain=90 AND revision=1")=="0"
assert sql("SELECT COUNT(*) FROM ip_alt_trust_scope WHERE scope_kind=0 AND state=1 AND allocation_domain=91 AND revision=3")=="1"
sql(occurrence(202,domain=91,realm=3))
assert sql("SELECT COUNT(*) FROM ip_alt_trusted_occurrence WHERE request_key='request-a'")=="2"
assert sql("SELECT COUNT(*) FROM ip_alt_natural_event")=="2"
print("PASS six-table structural constraints, two recipients shared occurrence, exact IPN1, rollback and independent settlement, revoked history and fresh generation, stale domain refusal",flush=True)
print("Synthetic SQL transitions only; no verified protected writer, real canonical proof, external registry or live authority",flush=True)

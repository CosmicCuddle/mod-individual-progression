"""Synthetic MySQL tests. Hosted CI only; never connect to any server outside a fresh Docker container."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import time

DB = "rep_capital_synthetic"
CORE = "020b2b3c41c439d4e85a3d93e12315f1bb761366"
BLOB = "920dcc7d4ed8ee46d61ded236a776b668ca86695"
TABLES = ("characters", "character_reputation", "character_queststatus_rewarded")
BACKUP = "naxx_rep_capital_correction_backup"
MARKER = "naxx_rep_capital_correction_marker"
APPLY = "naxx_rep_capital_correction_apply_v2"
ROLLBACK = "naxx_rep_capital_correction_rollback_v2"
TOKEN = "OWNER_APPROVED_OFFLINE_CORRECTION_V1"
RESTORE = "OWNER_APPROVED_OFFLINE_ROLLBACK_V1"

def run(args, data=None, check=True):
    p = subprocess.run(args, input=data, text=True, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=180)
    if check and p.returncode:
        raise RuntimeError(f"{args[0]} failed: {p.stderr[-4000:]}")
    return p

def digest(rows):
    lines = ["%d:%d:%d:%d:%d" % row for row in sorted(rows)]
    return hashlib.sha256("".join(hashlib.sha256(x.encode()).hexdigest() for x in lines).encode()).hexdigest()

def main():
    if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
        raise SystemExit("GitHub-hosted disposable runner required")
    base, core = map(Path, sys.argv[1:3])
    candidate = base / "tests/rep_capital/rep_capital_synthetic.sql"
    assert run(["git", "-C", str(core), "rev-parse", "HEAD"]).stdout.strip() == CORE
    assert run(["git", "hash-object", str(candidate)]).stdout.strip() == BLOB
    sql = candidate.read_text()
    ddl = []
    for t in TABLES:
        s = (core / "data/sql/base/db_characters" / (t + ".sql")).read_text()
        m = re.search(r"^CREATE TABLE .*?ENGINE=InnoDB[^;]*;", s, re.M | re.S)
        assert m, t
        ddl.append(m.group(0))
    fixture = "\n".join(ddl) + """
INSERT INTO characters (guid,account,name,race,class,level,taximask,innTriggerId,deleteDate) VALUES
(101,1,'fixturealpha',6,11,50,'',0,NULL),
(102,1,'fixturebeta',8,8,60,'',0,NULL),
(103,2,'fixturehuman',1,1,60,'',0,NULL),
(104,3,'fixturebot',2,1,60,'',0,NULL),
(105,4,'fixturetbc',10,8,27,'',0,NULL),
(106,5,'fixtureold',11,1,60,'',0,NULL),
(107,6,'fixturegone',1,1,60,'',0,1),
(108,0,'fixturenoacct',1,1,60,'',0,NULL),
(110,7,'fixturealt',3,1,60,'',0,NULL);
INSERT INTO character_queststatus_rewarded (guid,quest,active) VALUES (105,66008,1),(106,66018,0),(110,66007,1);
INSERT INTO character_reputation (guid,faction,standing,flags) VALUES
(101,81,40000,17),(101,911,100,17),(102,76,40000,17),(102,930,3,6),
(103,72,101,17),(103,47,1,17),(103,54,-100,6),(103,69,0,6),(103,911,19,17),(103,529,1000,17),
(104,76,99,17),(104,930,7,17),(105,911,500,17),(105,76,500,17),
(106,930,700,17),(106,72,700,17),(107,72,800,17),(108,72,900,17),(109,72,1000,17),(110,54,5,17);
"""
    # Deliberately independent oracle, not selected by the procedure's SQL.
    expected = [(101,911,100,0,17),(102,930,3,0,6),(103,72,101,50,17),
                (103,47,1,0,17),(103,911,19,0,17),(104,76,99,49,17),
                (104,930,7,0,17),(110,54,5,2,17)]
    expected_digest = digest(expected)
    removed = sum(a-b for _,_,a,b,_ in expected)
    cid = run(["docker","run","-d","--network","none","-e",
               "MYSQL_ALLOW_EMPTY_PASSWORD=yes","mysql:8.0.46"]).stdout.strip()
    assert re.fullmatch(r"[0-9a-f]{64}",cid), cid
    try:
        assert run(["docker","inspect","--format","{{.HostConfig.NetworkMode}}",cid]).stdout.strip()=="none"
        def mysql(s, check=True, db=True):
            args = ["docker","exec","-i",cid,"mysql","--no-defaults","--batch","--raw","--skip-column-names","-uroot"]
            if db:
                args.append(DB)
            return run(args,s,check)
        def out(s):
            return mysql(s).stdout.strip()
        for _ in range(90):
            if mysql("SELECT 1;",False,False).returncode == 0:
                time.sleep(2)
                if mysql("SELECT 1;",False,False).returncode == 0:
                    break
            time.sleep(2)
        else:
            raise RuntimeError("Disposable MySQL did not start")
        version = mysql("SELECT VERSION();",True,False).stdout.strip()
        assert version.split("-")[0] == "8.0.46",version
        print("MySQL",version,flush=True)
        def reset():
            mysql(f"DROP DATABASE IF EXISTS {DB}; CREATE DATABASE {DB};",db=False)
            mysql(fixture)
            mysql(sql)
        def snapshot():
            return tuple(out(f"SELECT * FROM {t} ORDER BY 1,2;") for t in (*TABLES,BACKUP,MARKER))
        def rep_rows():
            return {tuple(map(int,line.split("\t"))) for line in out("SELECT guid,faction,standing,flags FROM character_reputation ORDER BY guid,faction;").splitlines()}
        def apply(rows=expected, token=TOKEN, fingerprint=None, later=2):
            return (f"CALL {APPLY}('{token}',{len(rows)},{sum(a-b for _,_,a,b,_ in rows)},"
                    f"{later},'{fingerprint or digest(rows)}');")
        def rollback(token=RESTORE):
            return f"CALL {ROLLBACK}('{token}');"
        def refuse(statement, message):
            before = snapshot()
            p = mysql(statement,False)
            assert p.returncode != 0 and message in p.stderr,(p.returncode,p.stdout,p.stderr)
            assert snapshot()==before,"Refusal changed persistent data"
            print("PASS refusal:",message,flush=True)
        reset()
        original = rep_rows()
        refuse(apply(token="INVALID"),"Approval and refreshed offline preview required")
        mysql("UPDATE characters SET online=1 WHERE guid=104;")
        refuse(apply(),"Online characters remain")
        mysql("UPDATE characters SET online=0 WHERE guid=104;")
        mysql("UPDATE characters SET name='wrongfixture' WHERE guid=101;")
        refuse(apply(),"Protected identities do not match")
        mysql("UPDATE characters SET name='fixturealpha' WHERE guid=101;")
        refuse(apply(later=1),"Recorded later-stage count changed")
        refuse(apply(rows=expected[:-1]),"Offline preview totals changed")
        refuse(apply(fingerprint="0"*64),"Exact candidate fingerprint differs")
        # Equal aggregate but different candidate records.
        mysql("UPDATE character_reputation SET standing=103 WHERE guid=103 AND faction=72; UPDATE character_reputation SET standing=97 WHERE guid=104 AND faction=76;")
        refuse(apply(),"Exact candidate fingerprint differs")
        mysql("UPDATE character_reputation SET standing=101 WHERE guid=103 AND faction=72; UPDATE character_reputation SET standing=99 WHERE guid=104 AND faction=76;")
        mysql("INSERT INTO character_reputation (guid,faction,standing,flags) VALUES (103,930,-5,6);")
        refuse(apply(expected+[(103,930,-5,0,6)]),"Negative offset detected")
        mysql("DELETE FROM character_reputation WHERE guid=103 AND faction=930;")
        assert rep_rows()==original
        p=mysql("SET SESSION group_concat_max_len=1024; "+apply()+" SELECT @@SESSION.group_concat_max_len;")
        assert p.stdout.splitlines()[-1]=="1024",p.stdout
        after = original.copy()
        for g,f,old,new,flags in expected:
            after.remove((g,f,old,flags))
            after.add((g,f,new,flags))
        assert rep_rows()==after
        assert out(f"SELECT state,affected_rows,points_removed,candidate_digest FROM {MARKER};")==f"applied\t{len(expected)}\t{removed}\t{expected_digest}"
        assert {tuple(map(int,line.split("\t"))) for line in out(f"SELECT guid,faction,old_standing,new_standing,old_flags FROM {BACKUP};").splitlines()}==set(expected)
        print("PASS exact correction, flags, backup, marker, protected, odd rounding, later history, session restoration",flush=True)
        refuse(apply(),"Correction already recorded or backup exists")
        refuse(rollback("INVALID"),"Rollback requires separate approval")
        mysql("UPDATE character_reputation SET flags=18 WHERE guid=103 AND faction=72;")
        refuse(rollback(),"Backup or current reputation changed")
        mysql("UPDATE character_reputation SET flags=17 WHERE guid=103 AND faction=72;")
        mysql(f"UPDATE {BACKUP} SET old_standing=102 WHERE guid=103 AND faction=72;")
        refuse(rollback(),"Exact candidate fingerprint differs")
        mysql(f"UPDATE {BACKUP} SET old_standing=101 WHERE guid=103 AND faction=72;")
        mysql(rollback())
        assert rep_rows()==original
        assert out(f"SELECT state FROM {MARKER};")=="rolled_back"
        assert out(f"SELECT COUNT(*) FROM {BACKUP};")==str(len(expected))
        print("PASS exact rollback; backup and marker retained",flush=True)
        refuse(apply(),"Correction already recorded or backup exists")
        refuse(rollback(),"No applied correction to roll back")
        # Failure after the UPDATE must roll back all row and marker changes.
        reset()
        mysql(f"DROP PROCEDURE {APPLY}; DROP PROCEDURE {ROLLBACK};")
        anchor="    IF ROW_COUNT()<>v_rows THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Changed row count mismatch'; END IF;"
        assert sql.count(anchor)==1
        mysql(sql.replace(anchor,"    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Injected post-update failure';"))
        refuse(apply(),"Injected post-update failure")
        assert rep_rows()==original
        print("PASS transactional failure injection",flush=True)
        print("All synthetic MySQL capital correction tests passed.",flush=True)
    finally:
        run(["docker","rm","-f","-v",cid],check=False)

if __name__ == "__main__":
    main()

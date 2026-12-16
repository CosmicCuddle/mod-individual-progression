-- Fresh disposable ip_paid_harness only, after the original, purchase,
-- and lease schemas/fixtures. No updates to existing character rows.
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId)
VALUES (1206,1,'AltTest1206',1,1,0,60,40000000,'',0);
INSERT INTO character_settings(guid,source,data)
VALUES (1206,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO character_queststatus_rewarded(guid,quest,active)
VALUES (1206,66001,1),(1206,66002,1),(1206,66003,1),(1206,66004,1),
(1206,66005,1),(1206,66006,1),(1206,66007,1);

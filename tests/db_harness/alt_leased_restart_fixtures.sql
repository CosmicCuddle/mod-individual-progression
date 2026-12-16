-- Fresh disposable ip_paid_harness only, after candidate lease/effect schemas.
-- Dedicated two-process restart fixture. Never execute on owner data.
INSERT INTO characters(guid,account,name,race,class,gender,level,money) VALUES
(1214,1,'AltRestartCommit',1,1,0,60,40000000),
(1215,1,'AltRestartPending',1,1,0,60,40000000);
INSERT INTO character_settings(guid,source,data) VALUES
(1214,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1215,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');

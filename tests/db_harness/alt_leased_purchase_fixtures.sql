-- Disposable fixture only, after lease/effect schemas and original purchase fixtures.
-- Never execute against live data. No deletes, resets, or automatic updater.
INSERT INTO characters(guid,account,name,race,class,gender,level,money) VALUES
(1210,1,'AltLifeTbc',1,1,0,60,40000000),
(1211,1,'AltLifeTravel',1,1,0,60,40000000),
(1212,1,'AltLifeBundle',1,1,0,60,40000000),
(1213,1,'AltLifeRace',1,1,0,60,40000000);
INSERT INTO character_settings(guid,source,data) VALUES
(1210,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1211,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1212,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1213,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO character_queststatus_rewarded(guid,quest,active) VALUES
(1210,66001,1),(1210,66002,1),(1210,66003,1),(1210,66004,1),
(1210,66005,1),(1210,66006,1),(1210,66007,1);

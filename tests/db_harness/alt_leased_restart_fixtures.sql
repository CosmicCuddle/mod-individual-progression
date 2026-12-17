-- Fresh disposable ip_paid_harness only, after candidate lease/effect schemas.
-- Dedicated two-process restart fixture. Never execute on owner data.
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES
(1214,1,'AltTest1214',1,1,0,60,40000000,'',0),
(1215,1,'AltTest1215',1,1,0,60,40000000,'',0),
(1216,1,'AltTest1216',1,1,0,60,40000000,'',0),
(1217,1,'AltTest1217',1,1,0,60,40000000,'',0);
INSERT INTO character_settings(guid,source,data) VALUES
(1214,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1215,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1216,'ip_paid_expansion','0 0 0 1 0 0 0 0 '),
(1217,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');

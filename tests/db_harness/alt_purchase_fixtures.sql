-- Disposable fresh ip_paid_harness fixture only. Apply after historical
-- harness_setup.sql, alt_purchase_schema_candidate.sql, alt_purchase_assertions.sql.
-- No automatic migration, deletes or resets. Reusing a fixture must fail.
INSERT INTO harness_alt_assertion(operation_id,phase,ok)
VALUES (200,0,IF(BINARY DATABASE()=BINARY 'ip_paid_harness',1,0));
START TRANSACTION;
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES (1201,1,'AltTest1201',1,1,0,60,40000000,'',0);
INSERT INTO character_settings(guid,source,data) VALUES (1201,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,before_travel_operation,before_expansion_raw,purchase_epoch) VALUES (201,1201,1,1,2,0,7,7,1205,1,1,1,36225000,40000000,0,0,0,'0 0 0 1 0 0 0 0 ',1800000000);
INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES (1201,201);
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES (1202,1,'AltTest1202',1,1,0,60,40000000,'',0);
INSERT INTO character_settings(guid,source,data) VALUES (1202,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,before_travel_operation,before_expansion_raw,purchase_epoch) VALUES (202,1202,1,1,2,0,7,7,1205,1,1,1,36225000,40000000,0,0,0,'0 0 0 1 0 0 0 0 ',1800000000);
INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES (1202,202);
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES (1203,1,'AltTest1203',1,1,0,60,40000001,'',0);
INSERT INTO character_settings(guid,source,data) VALUES (1203,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,before_travel_operation,before_expansion_raw,purchase_epoch) VALUES (203,1203,1,1,2,0,7,7,1205,1,1,1,36225000,40000000,0,0,0,'0 0 0 1 0 0 0 0 ',1800000000);
INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES (1203,203);
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES (1204,1,'AltTest1204',1,1,0,60,40000000,'',0);
INSERT INTO character_settings(guid,source,data) VALUES (1204,'ip_paid_expansion','0 0 0 1 0 0 0 0 ');
INSERT INTO character_queststatus_rewarded(guid,quest,active) VALUES (1204,66001,1),(1204,66002,1),(1204,66003,1),(1204,66004,1),(1204,66005,1),(1204,66006,1),(1204,66007,1);
INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,before_travel_operation,before_expansion_raw,purchase_epoch) VALUES (204,1204,1,1,3,7,7,0,0,0,1,1,25000000,40000000,127,0,0,'0 0 0 1 0 0 0 0 ',1800000000);
INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES (1204,204);
INSERT INTO characters(guid,account,name,race,class,gender,level,money,taximask,innTriggerId) VALUES (1205,1,'AltTest1205',1,1,0,60,0,'',0);
INSERT INTO character_queststatus_rewarded(guid,quest,active) VALUES (1205,66001,1),(1205,66002,1),(1205,66003,1),(1205,66004,1),(1205,66005,1),(1205,66006,1),(1205,66007,1);
COMMIT;

-- Register only the IP spell adapter; preserve any other bindings and item charges.
DELETE FROM `spell_script_names` WHERE `spell_id` = 21358 AND `ScriptName` = 'spell_ip_aqual_quintessence';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES (21358, 'spell_ip_aqual_quintessence');

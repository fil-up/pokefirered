SaffronCity_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, SaffronCity_OnTransition
	.byte 0

SaffronCity_OnTransition::
	setworldmapflag FLAG_WORLD_MAP_SAFFRON_CITY
	call_if_unset FLAG_RESCUED_MR_FUJI, SaffronCity_EventScript_MoveDoorGuardGrunt
	end

SaffronCity_EventScript_MoveDoorGuardGrunt::
	setobjectxyperm LOCALID_SAFFRON_DOOR_GUARD_GRUNT, 33, 31
	return

SaffronCity_EventScript_RocketGrunt1::
	msgbox SaffronCity_Text_WhatDoYouWantGetLost, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt2::
	msgbox SaffronCity_Text_BossTakeTownForTeamRocket, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt3::
	msgbox SaffronCity_Text_DontGetDefiantOrIllHurtYou, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt4::
	msgbox SaffronCity_Text_SaffronBelongsToTeamRocket, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt5::
	msgbox SaffronCity_Text_CriminalLifeMakesMeFeelAlive, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt6::
	msgbox SaffronCity_Text_WatchWhereYoureWalking, MSGBOX_NPC
	end

SaffronCity_EventScript_RocketGrunt7::
	msgbox SaffronCity_Text_WeCanExploitMonsAroundWorld, MSGBOX_NPC
	end

SaffronCity_EventScript_DoorGuardGrunt::
	lock
	goto_if_set FLAG_RESCUED_MR_FUJI, SaffronCity_EventScript_DoorGuardAsleep
	applymovement LOCALID_SAFFRON_DOOR_GUARD_GRUNT, Common_Movement_FacePlayer
	waitmovement 0
	msgbox SaffronCity_Text_ImASecurityGuard
	release
	end

SaffronCity_EventScript_DoorGuardAsleep::
	textcolor NPC_TEXT_COLOR_NEUTRAL
	msgbox SaffronCity_Text_HesTakingASnooze
	release
	end

SaffronCity_EventScript_WorkerM::
	msgbox SaffronCity_Text_YouBeatTeamRocket, MSGBOX_NPC
	end

SaffronCity_EventScript_Youngster::
	msgbox SaffronCity_Text_SafeToGoOutAgain, MSGBOX_NPC
	end

SaffronCity_EventScript_Lass::
	msgbox SaffronCity_Text_PeopleComingBackToSaffron, MSGBOX_NPC
	end

SaffronCity_EventScript_Boy::
	msgbox SaffronCity_Text_FlewHereOnPidgeot, MSGBOX_NPC
	end

SaffronCity_EventScript_Pidgeot::
	lock
	faceplayer
	waitse
	playmoncry SPECIES_PIDGEOT, CRY_MODE_NORMAL
	msgbox SaffronCity_Text_Pidgeot
	waitmoncry
	release
	end

SaffronCity_EventScript_Man::
	msgbox SaffronCity_Text_SawRocketBossEscaping, MSGBOX_NPC
	end

SaffronCity_EventScript_CitySign::
	lockall
	lessonmenu SaffronCity_EventScript_CitySign_Talk, MULTICHOICE_LESSON_READ
	msgbox SaffronCity_Text_CitySignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_HEALTH_POLICY
	goto_if_eq VAR_RESULT, FALSE, SaffronCity_EventScript_CitySign_Done
	goto_if_set FLAG_LESSON_REWARD_HEALTH_POLICY, SaffronCity_EventScript_CitySign_Done
	msgbox SaffronCity_Text_CitySignReward
	giveitem ITEM_SUPER_POTION
	setflag FLAG_LESSON_REWARD_HEALTH_POLICY
SaffronCity_EventScript_CitySign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
SaffronCity_EventScript_CitySign_Talk::
	msgbox SaffronCity_Text_CitySign, MSGBOX_SIGN
	end

SaffronCity_EventScript_DojoSign::
	msgbox SaffronCity_Text_FightingDojo, MSGBOX_SIGN
	end

SaffronCity_EventScript_GymSign::
	lockall
	famechecker FAMECHECKER_SABRINA, 0
	msgbox SaffronCity_Text_GymSign
	releaseall
	end

SaffronCity_EventScript_TrainerTips1::
	lockall
	lessonmenu SaffronCity_EventScript_TrainerTips1_Talk, MULTICHOICE_LESSON_READ
	msgbox SaffronCity_Text_TrainerTips1Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_WHY_REGULATE
	goto_if_eq VAR_RESULT, FALSE, SaffronCity_EventScript_TrainerTips1_Done
	goto_if_set FLAG_LESSON_REWARD_WHY_REGULATE, SaffronCity_EventScript_TrainerTips1_Done
	msgbox SaffronCity_Text_TrainerTips1Reward
	giveitem ITEM_GREAT_BALL
	setflag FLAG_LESSON_REWARD_WHY_REGULATE
SaffronCity_EventScript_TrainerTips1_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
SaffronCity_EventScript_TrainerTips1_Talk::
	msgbox SaffronCity_Text_FullHealCuresStatus, MSGBOX_SIGN
	end

SaffronCity_EventScript_TrainerTips2::
	lockall
	lessonmenu SaffronCity_EventScript_TrainerTips2_Talk, MULTICHOICE_LESSON_READ
	msgbox SaffronCity_Text_TrainerTips2Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_TAXES_HSAS_FSAS
	goto_if_eq VAR_RESULT, FALSE, SaffronCity_EventScript_TrainerTips2_Done
	goto_if_set FLAG_LESSON_REWARD_TAXES_HSAS_FSAS, SaffronCity_EventScript_TrainerTips2_Done
	msgbox SaffronCity_Text_TrainerTips2Reward
	giveitem ITEM_MAX_REPEL
	setflag FLAG_LESSON_REWARD_TAXES_HSAS_FSAS
SaffronCity_EventScript_TrainerTips2_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
SaffronCity_EventScript_TrainerTips2_Talk::
	msgbox SaffronCity_Text_GreatBallImprovedCatchRate, MSGBOX_SIGN
	end

SaffronCity_EventScript_SilphCoSign::
	msgbox SaffronCity_Text_SilphCoSign, MSGBOX_SIGN
	end

SaffronCity_EventScript_MrPsychicsHouseSign::
	msgbox SaffronCity_Text_MrPsychicsHouse, MSGBOX_SIGN
	end

SaffronCity_EventScript_SilphProductSign::
	msgbox SaffronCity_Text_SilphsLatestProduct, MSGBOX_SIGN
	end

SaffronCity_EventScript_TrainerFanClubSign::
	msgbox SaffronCity_Text_TrainerFanClubSign, MSGBOX_SIGN
	end

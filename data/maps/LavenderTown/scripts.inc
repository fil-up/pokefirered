LavenderTown_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, LavenderTown_OnTransition
	.byte 0

LavenderTown_OnTransition::
	setworldmapflag FLAG_WORLD_MAP_LAVENDER_TOWN
	setvar VAR_MAP_SCENE_S_S_ANNE_2F_CORRIDOR, 1
	setflag FLAG_HIDE_SS_ANNE_RIVAL
	end

LavenderTown_EventScript_LittleGirl::
	lock
	faceplayer
	msgbox LavenderTown_Text_DoYouBelieveInGhosts, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, LavenderTown_EventScript_LittleGirlBelieve
	msgbox LavenderTown_Text_JustImaginingWhiteHand
	release
	end

LavenderTown_EventScript_LittleGirlBelieve::
	msgbox LavenderTown_Text_SoThereAreBelievers
	release
	end

LavenderTown_EventScript_WorkerM::
	msgbox LavenderTown_Text_TownKnownAsMonGraveSite, MSGBOX_NPC
	end

LavenderTown_EventScript_Boy::
	msgbox LavenderTown_Text_GhostsAppearedInTower, MSGBOX_NPC
	end

LavenderTown_EventScript_TownSign::
	lockall
	lessonmenu LavenderTown_EventScript_TownSign_Talk, MULTICHOICE_LESSON_READ
	msgbox LavenderTown_Text_TownSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_WHO_REPORTS_WHAT
	goto_if_eq VAR_RESULT, FALSE, LavenderTown_EventScript_TownSign_Done
	goto_if_set FLAG_LESSON_REWARD_WHO_REPORTS_WHAT, LavenderTown_EventScript_TownSign_Done
	msgbox LavenderTown_Text_TownSignReward
	giveitem ITEM_GREAT_BALL
	setflag FLAG_LESSON_REWARD_WHO_REPORTS_WHAT
LavenderTown_EventScript_TownSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
LavenderTown_EventScript_TownSign_Talk::
	msgbox LavenderTown_Text_TownSign, MSGBOX_SIGN
	end

LavenderTown_EventScript_SilphScopeNotice::
	msgbox LavenderTown_Text_SilphScopeNotice, MSGBOX_SIGN
	end

LavenderTown_EventScript_VolunteerHouseSign::
	msgbox LavenderTown_Text_VolunteerPokemonHouse, MSGBOX_SIGN
	end

LavenderTown_EventScript_PokemonTowerSign::
	lockall
	lessonmenu LavenderTown_EventScript_PokemonTowerSign_Talk, MULTICHOICE_LESSON_READ
	msgbox LavenderTown_Text_PokemonTowerSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_THE_ACTUARIAL_OPINION
	goto_if_eq VAR_RESULT, FALSE, LavenderTown_EventScript_PokemonTowerSign_Done
	goto_if_set FLAG_LESSON_REWARD_THE_ACTUARIAL_OPINION, LavenderTown_EventScript_PokemonTowerSign_Done
	msgbox LavenderTown_Text_PokemonTowerSignReward
	giveitem ITEM_ICE_HEAL
	setflag FLAG_LESSON_REWARD_THE_ACTUARIAL_OPINION
LavenderTown_EventScript_PokemonTowerSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
LavenderTown_EventScript_PokemonTowerSign_Talk::
	msgbox LavenderTown_Text_PokemonTowerSign, MSGBOX_SIGN
	end

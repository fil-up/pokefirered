CeladonCity_DepartmentStore_4F_MapScripts::
	.byte 0

CeladonCity_DepartmentStore_4F_EventScript_Man::
	lock
	faceplayer
	lessonmenu CeladonCity_DepartmentStore_4F_EventScript_Man_Talk, MULTICHOICE_LESSON_TALK
	msgbox CeladonCity_DepartmentStore_4F_Text_ManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_H2_UNDERWRITING_RISK
	goto_if_eq VAR_RESULT, FALSE, CeladonCity_DepartmentStore_4F_EventScript_Man_Done
	goto_if_set FLAG_LESSON_REWARD_H2_UNDERWRITING_RISK, CeladonCity_DepartmentStore_4F_EventScript_Man_Done
	msgbox CeladonCity_DepartmentStore_4F_Text_ManReward
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_H2_UNDERWRITING_RISK
CeladonCity_DepartmentStore_4F_EventScript_Man_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
CeladonCity_DepartmentStore_4F_EventScript_Man_Talk::
	msgbox CeladonCity_DepartmentStore_4F_Text_GettingPokeDollAsPresent, MSGBOX_NPC
	end

CeladonCity_DepartmentStore_4F_EventScript_Youngster::
	msgbox CeladonCity_DepartmentStore_4F_Text_CanRunAwayWithPokeDoll, MSGBOX_NPC
	end

CeladonCity_DepartmentStore_4F_EventScript_FloorSign::
	msgbox CeladonCity_DepartmentStore_4F_Text_FloorSign, MSGBOX_SIGN
	end

CeladonCity_DepartmentStore_4F_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart CeladonCity_DepartmentStore_4F_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
CeladonCity_DepartmentStore_4F_Items::
	.2byte ITEM_POKE_DOLL
	.2byte ITEM_RETRO_MAIL
	.2byte ITEM_FIRE_STONE
	.2byte ITEM_THUNDER_STONE
	.2byte ITEM_WATER_STONE
	.2byte ITEM_LEAF_STONE
	.2byte ITEM_NONE
	release
	end

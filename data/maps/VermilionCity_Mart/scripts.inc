VermilionCity_Mart_MapScripts::
	.byte 0

VermilionCity_Mart_EventScript_CooltrainerF::
	msgbox VermilionCity_Mart_Text_MonsGoodOrBadDependingOnTrainer, MSGBOX_NPC
	end

VermilionCity_Mart_EventScript_BaldingMan::
	lock
	faceplayer
	lessonmenu VermilionCity_Mart_EventScript_BaldingMan_Talk, MULTICHOICE_LESSON_TALK
	msgbox VermilionCity_Mart_Text_BaldingManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_ASOP_5_INCURRED_CLAIMS
	goto_if_eq VAR_RESULT, FALSE, VermilionCity_Mart_EventScript_BaldingMan_Done
	goto_if_set FLAG_LESSON_REWARD_ASOP_5_INCURRED_CLAIMS, VermilionCity_Mart_EventScript_BaldingMan_Done
	msgbox VermilionCity_Mart_Text_BaldingManReward
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_ASOP_5_INCURRED_CLAIMS
VermilionCity_Mart_EventScript_BaldingMan_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
VermilionCity_Mart_EventScript_BaldingMan_Talk::
	msgbox VermilionCity_Mart_Text_TeamRocketAreWickedPeople, MSGBOX_NPC
	end

VermilionCity_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart VermilionCity_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
VermilionCity_Mart_Items::
	.2byte ITEM_POKE_BALL
	.2byte ITEM_SUPER_POTION
	.2byte ITEM_ANTIDOTE
	.2byte ITEM_PARALYZE_HEAL
	.2byte ITEM_AWAKENING
	.2byte ITEM_ICE_HEAL
	.2byte ITEM_REPEL
	.2byte ITEM_NONE
	release
	end

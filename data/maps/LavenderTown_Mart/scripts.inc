LavenderTown_Mart_MapScripts::
	.byte 0

LavenderTown_Mart_EventScript_BaldingMan::
	lock
	faceplayer
	lessonmenu LavenderTown_Mart_EventScript_BaldingMan_Talk, MULTICHOICE_LESSON_TALK
	msgbox LavenderTown_Mart_Text_BaldingManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_GAAP_FOR_INSURERS
	goto_if_eq VAR_RESULT, FALSE, LavenderTown_Mart_EventScript_BaldingMan_Done
	goto_if_set FLAG_LESSON_REWARD_GAAP_FOR_INSURERS, LavenderTown_Mart_EventScript_BaldingMan_Done
	msgbox LavenderTown_Mart_Text_BaldingManReward
	giveitem ITEM_AWAKENING
	setflag FLAG_LESSON_REWARD_GAAP_FOR_INSURERS
LavenderTown_Mart_EventScript_BaldingMan_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
LavenderTown_Mart_EventScript_BaldingMan_Talk::
	msgbox LavenderTown_Mart_Text_SearchingForStatRaiseItems, MSGBOX_NPC
	end

LavenderTown_Mart_EventScript_Rocker::
	msgbox LavenderTown_Mart_Text_DidYouBuyRevives, MSGBOX_NPC
	end

LavenderTown_Mart_EventScript_Youngster::
	msgbox LavenderTown_Mart_Text_TrainerDuosCanChallengeYou, MSGBOX_NPC
	end

LavenderTown_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart LavenderTown_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
LavenderTown_Mart_Items::
	.2byte ITEM_GREAT_BALL
	.2byte ITEM_SUPER_POTION
	.2byte ITEM_REVIVE
	.2byte ITEM_ANTIDOTE
	.2byte ITEM_PARALYZE_HEAL
	.2byte ITEM_BURN_HEAL
	.2byte ITEM_ICE_HEAL
	.2byte ITEM_ESCAPE_ROPE
	.2byte ITEM_SUPER_REPEL
	.2byte ITEM_NONE
	release
	end

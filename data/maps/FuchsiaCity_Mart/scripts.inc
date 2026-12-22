FuchsiaCity_Mart_MapScripts::
	.byte 0

FuchsiaCity_Mart_EventScript_CooltrainerF::
	msgbox FuchsiaCity_Mart_Text_DidYouTryXSpeed, MSGBOX_NPC
	end

FuchsiaCity_Mart_EventScript_Gentleman::
	lock
	faceplayer
	lessonmenu FuchsiaCity_Mart_EventScript_Gentleman_Talk, MULTICHOICE_LESSON_TALK
	msgbox FuchsiaCity_Mart_Text_GentlemanLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_MA_SUPPLEMENTAL_BENEFITS
	goto_if_eq VAR_RESULT, FALSE, FuchsiaCity_Mart_EventScript_Gentleman_Done
	goto_if_set FLAG_LESSON_REWARD_MA_SUPPLEMENTAL_BENEFITS, FuchsiaCity_Mart_EventScript_Gentleman_Done
	msgbox FuchsiaCity_Mart_Text_GentlemanReward
	giveitem ITEM_ICE_HEAL
	setflag FLAG_LESSON_REWARD_MA_SUPPLEMENTAL_BENEFITS
FuchsiaCity_Mart_EventScript_Gentleman_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
FuchsiaCity_Mart_EventScript_Gentleman_Talk::
	msgbox FuchsiaCity_Mart_Text_DontTheyHaveSafariZonePennants, MSGBOX_NPC
	end

FuchsiaCity_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart FuchsiaCity_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
FuchsiaCity_Mart_Items::
	.2byte ITEM_ULTRA_BALL
	.2byte ITEM_GREAT_BALL
	.2byte ITEM_SUPER_POTION
	.2byte ITEM_REVIVE
	.2byte ITEM_FULL_HEAL
	.2byte ITEM_MAX_REPEL
	.2byte ITEM_NONE
	release
	end

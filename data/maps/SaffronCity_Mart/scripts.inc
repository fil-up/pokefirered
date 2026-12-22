SaffronCity_Mart_MapScripts::
	.byte 0

SaffronCity_Mart_EventScript_Lass::
	msgbox SaffronCity_Mart_Text_ReviveIsCostly, MSGBOX_NPC
	end

SaffronCity_Mart_EventScript_Youngster::
	lock
	faceplayer
	lessonmenu SaffronCity_Mart_EventScript_Youngster_Talk, MULTICHOICE_LESSON_TALK
	msgbox SaffronCity_Mart_Text_YoungsterLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_GROUP_RULES_COB_HMO
	goto_if_eq VAR_RESULT, FALSE, SaffronCity_Mart_EventScript_Youngster_Done
	goto_if_set FLAG_LESSON_REWARD_GROUP_RULES_COB_HMO, SaffronCity_Mart_EventScript_Youngster_Done
	msgbox SaffronCity_Mart_Text_YoungsterReward
	giveitem ITEM_FULL_HEAL
	setflag FLAG_LESSON_REWARD_GROUP_RULES_COB_HMO
SaffronCity_Mart_EventScript_Youngster_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
SaffronCity_Mart_EventScript_Youngster_Talk::
	msgbox SaffronCity_Mart_Text_MaxRepelMoreEffectiveThanSuper, MSGBOX_NPC
	end

SaffronCity_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart SaffronCity_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
SaffronCity_Mart_Items::
	.2byte ITEM_GREAT_BALL
	.2byte ITEM_HYPER_POTION
	.2byte ITEM_REVIVE
	.2byte ITEM_FULL_HEAL
	.2byte ITEM_ESCAPE_ROPE
	.2byte ITEM_MAX_REPEL
	.2byte ITEM_NONE
	release
	end

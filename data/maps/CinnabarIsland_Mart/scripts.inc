CinnabarIsland_Mart_MapScripts::
	.byte 0

CinnabarIsland_Mart_EventScript_Woman::
	msgbox CinnabarIsland_Mart_Text_DontTheyHaveXAttack, MSGBOX_NPC
	end

CinnabarIsland_Mart_EventScript_Scientist::
	lock
	faceplayer
	lessonmenu CinnabarIsland_Mart_EventScript_Scientist_Talk, MULTICHOICE_LESSON_TALK
	msgbox CinnabarIsland_Mart_Text_ScientistLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_MLR_CORRIDORS_POOLS
	goto_if_eq VAR_RESULT, FALSE, CinnabarIsland_Mart_EventScript_Scientist_Done
	goto_if_set FLAG_LESSON_REWARD_MLR_CORRIDORS_POOLS, CinnabarIsland_Mart_EventScript_Scientist_Done
	msgbox CinnabarIsland_Mart_Text_ScientistReward
	giveitem ITEM_MAX_REVIVE
	setflag FLAG_LESSON_REWARD_MLR_CORRIDORS_POOLS
CinnabarIsland_Mart_EventScript_Scientist_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
CinnabarIsland_Mart_EventScript_Scientist_Talk::
	msgbox CinnabarIsland_Mart_Text_ExtraItemsNeverHurt, MSGBOX_NPC
	end

CinnabarIsland_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart CinnabarIsland_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
CinnabarIsland_Mart_Items::
	.2byte ITEM_ULTRA_BALL
	.2byte ITEM_GREAT_BALL
	.2byte ITEM_HYPER_POTION
	.2byte ITEM_REVIVE
	.2byte ITEM_FULL_HEAL
	.2byte ITEM_ESCAPE_ROPE
	.2byte ITEM_MAX_REPEL
	.2byte ITEM_NONE
	release
	end

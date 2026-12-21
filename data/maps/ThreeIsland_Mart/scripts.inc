ThreeIsland_Mart_MapScripts::
	.byte 0

ThreeIsland_Mart_EventScript_Clerk::
	goto_if_questlog EventScript_ReleaseEnd
	lock
	faceplayer
	message Text_MayIHelpYou
	waitmessage
	pokemart ThreeIsland_Mart_Items
	msgbox Text_PleaseComeAgain
	release
	end

	.align 2
ThreeIsland_Mart_Items::
	.2byte ITEM_ULTRA_BALL
	.2byte ITEM_HYPER_POTION
	.2byte ITEM_REVIVE
	.2byte ITEM_FULL_HEAL
	.2byte ITEM_ESCAPE_ROPE
	.2byte ITEM_MAX_REPEL
	.2byte ITEM_NONE
	release
	end

ThreeIsland_Mart_EventScript_Picnicker::
	msgbox ThreeIsland_Mart_Text_TrueThatCeldadonDeptStoreBigger, MSGBOX_NPC
	end

ThreeIsland_Mart_EventScript_BugCatcher::
	lock
	faceplayer
	lessonmenu ThreeIsland_Mart_EventScript_BugCatcher_Talk, MULTICHOICE_LESSON_TALK
	msgbox ThreeIsland_Mart_Text_BugCatcherLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_SILVER_LOADING_RA
	goto_if_eq VAR_RESULT, FALSE, ThreeIsland_Mart_EventScript_BugCatcher_Done
	goto_if_set FLAG_LESSON_REWARD_SILVER_LOADING_RA, ThreeIsland_Mart_EventScript_BugCatcher_Done
	msgbox ThreeIsland_Mart_Text_BugCatcherReward
	giveitem ITEM_RARE_CANDY
	setflag FLAG_LESSON_REWARD_SILVER_LOADING_RA
ThreeIsland_Mart_EventScript_BugCatcher_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
ThreeIsland_Mart_EventScript_BugCatcher_Talk::
	msgbox ThreeIsland_Mart_Text_PeopleHealWithBerriesFromForest, MSGBOX_NPC
	end

ThreeIsland_Mart_EventScript_Youngster::
	msgbox ThreeIsland_Mart_Text_BikersWereAboutToTrashMart, MSGBOX_NPC
	end

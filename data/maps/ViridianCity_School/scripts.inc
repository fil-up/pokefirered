ViridianCity_School_MapScripts::
	.byte 0

ViridianCity_School_EventScript_Lass::
	lock
	faceplayer
	msgbox ViridianCity_School_Text_TryingToMemorizeNotes
	closemessage
	applymovement LOCALID_SCHOOL_LASS, Common_Movement_WalkInPlaceFasterUp
	waitmovement 0
	release
	end

ViridianCity_School_EventScript_Woman::
	lock
	faceplayer
	msgbox ViridianCity_School_Text_ReadBlackboardCarefully
	closemessage
	applymovement LOCALID_SCHOOL_WOMAN, Common_Movement_FaceOriginalDirection
	waitmovement 0
	release
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
ViridianCity_School_EventScript_Notebook::
	lockall
	msgbox ViridianCity_School_Text_NotebookLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_UNPAID_CLAIM_PIECES
	goto_if_eq VAR_RESULT, FALSE, ViridianCity_School_EventScript_ExitBlackboard
	goto_if_set FLAG_LESSON_REWARD_UNPAID_CLAIM_PIECES, ViridianCity_School_EventScript_ExitBlackboard
	applymovement LOCALID_SCHOOL_LASS, Common_Movement_WalkInPlaceFasterUp
	waitmovement 0
	textcolor NPC_TEXT_COLOR_FEMALE
	msgbox ViridianCity_School_Text_LassSharesPrize
	giveitem ITEM_POKE_BALL
	setflag FLAG_LESSON_REWARD_UNPAID_CLAIM_PIECES
	releaseall
	end

@ Quiz hack: the blackboard is a lesson. Passing its check question the first
@ time earns a Potion from the teacher.
ViridianCity_School_EventScript_Blackboard::
	lockall
	msgbox ViridianCity_School_Text_BlackboardTodaysLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_DATES_AND_LAGS
	goto_if_eq VAR_RESULT, FALSE, ViridianCity_School_EventScript_ExitBlackboard
	goto_if_set FLAG_LESSON_REWARD_DATES_AND_LAGS, ViridianCity_School_EventScript_ExitBlackboard
	textcolor NPC_TEXT_COLOR_FEMALE
	msgbox ViridianCity_School_Text_PassedTodaysLesson
	giveitem ITEM_POTION
	setflag FLAG_LESSON_REWARD_DATES_AND_LAGS
	releaseall
	end

ViridianCity_School_EventScript_ExitBlackboard::
	releaseall
	end

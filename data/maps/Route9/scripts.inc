Route9_MapScripts::
	.byte 0

Route9_EventScript_RouteSign::
	lockall
	msgbox Route9_Text_RouteSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_PREMIUM_ACCOUNTING
	goto_if_eq VAR_RESULT, FALSE, Route9_EventScript_RouteSign_Done
	goto_if_set FLAG_LESSON_REWARD_PREMIUM_ACCOUNTING, Route9_EventScript_RouteSign_Done
	msgbox Route9_Text_RouteSignReward
	giveitem ITEM_POTION
	setflag FLAG_LESSON_REWARD_PREMIUM_ACCOUNTING
Route9_EventScript_RouteSign_Done::
	releaseall
	end

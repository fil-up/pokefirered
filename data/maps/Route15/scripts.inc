Route15_MapScripts::
	.byte 0

Route15_EventScript_RouteSign::
	lockall
	lessonmenu Route15_EventScript_RouteSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route15_Text_RouteSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_MA_BIDS_REBATES
	goto_if_eq VAR_RESULT, FALSE, Route15_EventScript_RouteSign_Done
	goto_if_set FLAG_LESSON_REWARD_MA_BIDS_REBATES, Route15_EventScript_RouteSign_Done
	msgbox Route15_Text_RouteSignReward
	giveitem ITEM_GREAT_BALL
	setflag FLAG_LESSON_REWARD_MA_BIDS_REBATES
Route15_EventScript_RouteSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route15_EventScript_RouteSign_Talk::
	msgbox Route15_Text_RouteSign, MSGBOX_SIGN
	end

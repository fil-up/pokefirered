Route14_MapScripts::
	.byte 0

Route14_EventScript_RouteSign::
	lockall
	lessonmenu Route14_EventScript_RouteSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route14_Text_RouteSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_PAYING_PROVIDERS
	goto_if_eq VAR_RESULT, FALSE, Route14_EventScript_RouteSign_Done
	goto_if_set FLAG_LESSON_REWARD_PAYING_PROVIDERS, Route14_EventScript_RouteSign_Done
	msgbox Route14_Text_RouteSignReward
	giveitem ITEM_SUPER_POTION
	setflag FLAG_LESSON_REWARD_PAYING_PROVIDERS
Route14_EventScript_RouteSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route14_EventScript_RouteSign_Talk::
	msgbox Route14_Text_RouteSign, MSGBOX_SIGN
	end

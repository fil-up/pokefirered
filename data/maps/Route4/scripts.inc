Route4_MapScripts::
	.byte 0

Route4_EventScript_Unused::
	end

Route4_EventScript_Woman::
	msgbox Route4_Text_TrippedOverGeodude, MSGBOX_NPC
	end

Route4_EventScript_MtMoonSign::
	msgbox Route4_Text_MtMoonEntrance, MSGBOX_SIGN
	end

Route4_EventScript_RouteSign::
	lockall
	lessonmenu Route4_EventScript_RouteSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route4_Text_RouteSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_ULTIMATE_IBNR_TAIL
	goto_if_eq VAR_RESULT, FALSE, Route4_EventScript_RouteSign_Done
	goto_if_set FLAG_LESSON_REWARD_ULTIMATE_IBNR_TAIL, Route4_EventScript_RouteSign_Done
	msgbox Route4_Text_LessonPrize
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_ULTIMATE_IBNR_TAIL
Route4_EventScript_RouteSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route4_EventScript_RouteSign_Talk::
	msgbox Route4_Text_RouteSign, MSGBOX_SIGN
	end

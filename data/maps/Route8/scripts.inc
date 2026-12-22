Route8_MapScripts::
	.byte 0

Route8_EventScript_UndergroundPathSign::
	lockall
	lessonmenu Route8_EventScript_UndergroundPathSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route8_Text_UndergroundPathSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_ASOP_21_AUDITORS
	goto_if_eq VAR_RESULT, FALSE, Route8_EventScript_UndergroundPathSign_Done
	goto_if_set FLAG_LESSON_REWARD_ASOP_21_AUDITORS, Route8_EventScript_UndergroundPathSign_Done
	msgbox Route8_Text_UndergroundPathSignReward
	giveitem ITEM_FULL_HEAL
	setflag FLAG_LESSON_REWARD_ASOP_21_AUDITORS
Route8_EventScript_UndergroundPathSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route8_EventScript_UndergroundPathSign_Talk::
	msgbox Route8_Text_UndergroundPathSign, MSGBOX_SIGN
	end

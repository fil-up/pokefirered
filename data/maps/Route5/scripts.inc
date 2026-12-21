Route5_MapScripts::
	.byte 0

Route5_EventScript_UndergroundPathSign::
	lockall
	lessonmenu Route5_EventScript_UndergroundPathSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route5_Text_UndergroundPathSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_NON_IBNR_RESERVES_MAP
	goto_if_eq VAR_RESULT, FALSE, Route5_EventScript_UndergroundPathSign_Done
	goto_if_set FLAG_LESSON_REWARD_NON_IBNR_RESERVES_MAP, Route5_EventScript_UndergroundPathSign_Done
	msgbox Route5_Text_UndergroundPathSignReward
	giveitem ITEM_POTION
	setflag FLAG_LESSON_REWARD_NON_IBNR_RESERVES_MAP
Route5_EventScript_UndergroundPathSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route5_EventScript_UndergroundPathSign_Talk::
	msgbox Route5_Text_UndergroundPathSign, MSGBOX_SIGN
	end

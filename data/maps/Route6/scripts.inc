Route6_MapScripts::
	.byte 0

Route6_EventScript_UndergroundPathSign::
	lockall
	lessonmenu Route6_EventScript_UndergroundPathSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route6_Text_UndergroundPathSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_UPR_AND_CONTRACT_RESERVES
	goto_if_eq VAR_RESULT, FALSE, Route6_EventScript_UndergroundPathSign_Done
	goto_if_set FLAG_LESSON_REWARD_UPR_AND_CONTRACT_RESERVES, Route6_EventScript_UndergroundPathSign_Done
	msgbox Route6_Text_UndergroundPathSignReward
	giveitem ITEM_POKE_BALL
	setflag FLAG_LESSON_REWARD_UPR_AND_CONTRACT_RESERVES
Route6_EventScript_UndergroundPathSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route6_EventScript_UndergroundPathSign_Talk::
	msgbox Route6_Text_UndergroundPathSign, MSGBOX_SIGN
	end

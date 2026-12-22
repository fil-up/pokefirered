Route13_MapScripts::
	.byte 0

Route13_EventScript_TrainerTips1::
	lockall
	lessonmenu Route13_EventScript_TrainerTips1_Talk, MULTICHOICE_LESSON_READ
	msgbox Route13_Text_TrainerTips1Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_PARTS_A_AND_B
	goto_if_eq VAR_RESULT, FALSE, Route13_EventScript_TrainerTips1_Done
	goto_if_set FLAG_LESSON_REWARD_PARTS_A_AND_B, Route13_EventScript_TrainerTips1_Done
	msgbox Route13_Text_TrainerTips1Reward
	giveitem ITEM_POKE_BALL
	setflag FLAG_LESSON_REWARD_PARTS_A_AND_B
Route13_EventScript_TrainerTips1_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route13_EventScript_TrainerTips1_Talk::
	msgbox Route13_Text_LookToLeftOfThatPost, MSGBOX_SIGN
	end

Route13_EventScript_TrainerTips2::
	lockall
	lessonmenu Route13_EventScript_TrainerTips2_Talk, MULTICHOICE_LESSON_READ
	msgbox Route13_Text_TrainerTips2Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_MEDIGAP_FINANCING
	goto_if_eq VAR_RESULT, FALSE, Route13_EventScript_TrainerTips2_Done
	goto_if_set FLAG_LESSON_REWARD_MEDIGAP_FINANCING, Route13_EventScript_TrainerTips2_Done
	msgbox Route13_Text_TrainerTips2Reward
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_MEDIGAP_FINANCING
Route13_EventScript_TrainerTips2_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route13_EventScript_TrainerTips2_Talk::
	msgbox Route13_Text_SelectToSwitchItems, MSGBOX_SIGN
	end

Route13_EventScript_RouteSign::
	msgbox Route13_Text_RouteSign, MSGBOX_SIGN
	end

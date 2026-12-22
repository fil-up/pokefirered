Route10_MapScripts::
	.byte 0

Route10_EventScript_Unused::
	end

Route10_EventScript_NorthRockTunnelSign::
	lockall
	lessonmenu Route10_EventScript_NorthRockTunnelSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route10_Text_NorthRockTunnelSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_EXPENSES_DAC_ASO
	goto_if_eq VAR_RESULT, FALSE, Route10_EventScript_NorthRockTunnelSign_Done
	goto_if_set FLAG_LESSON_REWARD_EXPENSES_DAC_ASO, Route10_EventScript_NorthRockTunnelSign_Done
	msgbox Route10_Text_NorthRockTunnelSignReward
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_EXPENSES_DAC_ASO
Route10_EventScript_NorthRockTunnelSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route10_EventScript_NorthRockTunnelSign_Talk::
	msgbox Route10_Text_RockTunnelDetourToLavender, MSGBOX_SIGN
	end

Route10_EventScript_SouthRockTunnelSign::
	lockall
	lessonmenu Route10_EventScript_SouthRockTunnelSign_Talk, MULTICHOICE_LESSON_READ
	msgbox Route10_Text_SouthRockTunnelSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_REFUNDS_CORRIDORS_MLR
	goto_if_eq VAR_RESULT, FALSE, Route10_EventScript_SouthRockTunnelSign_Done
	goto_if_set FLAG_LESSON_REWARD_REFUNDS_CORRIDORS_MLR, Route10_EventScript_SouthRockTunnelSign_Done
	msgbox Route10_Text_SouthRockTunnelSignReward
	giveitem ITEM_ESCAPE_ROPE
	setflag FLAG_LESSON_REWARD_REFUNDS_CORRIDORS_MLR
Route10_EventScript_SouthRockTunnelSign_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
Route10_EventScript_SouthRockTunnelSign_Talk::
	msgbox Route10_Text_RockTunnel, MSGBOX_SIGN
	end

Route10_EventScript_PowerPlantSign::
	msgbox Route10_Text_PowerPlant, MSGBOX_SIGN
	end

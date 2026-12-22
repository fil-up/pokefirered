VermilionCity_House3_MapScripts::
	.byte 0

VermilionCity_House3_EventScript_Boy::
	msgbox VermilionCity_House3_Text_PidgeyFlyLetterToSaffron, MSGBOX_NPC
	end

VermilionCity_House3_EventScript_Lass::
	msgbox VermilionCity_House3_Text_SendMyPidgeyToUnionRoom, MSGBOX_NPC
	end

VermilionCity_House3_EventScript_Pidgey::
	lock
	faceplayer
	waitse
	playmoncry SPECIES_PIDGEY, CRY_MODE_NORMAL
	msgbox VermilionCity_House3_Text_Pidgey
	waitmoncry
	release
	end

VermilionCity_House3_EventScript_Letter::
	lockall
	lessonmenu VermilionCity_House3_EventScript_Letter_Talk, MULTICHOICE_LESSON_READ
	msgbox VermilionCity_House3_Text_LetterLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_PDR_CALCULATING
	goto_if_eq VAR_RESULT, FALSE, VermilionCity_House3_EventScript_Letter_Done
	goto_if_set FLAG_LESSON_REWARD_PDR_CALCULATING, VermilionCity_House3_EventScript_Letter_Done
	msgbox VermilionCity_House3_Text_LetterReward
	giveitem ITEM_GREAT_BALL
	setflag FLAG_LESSON_REWARD_PDR_CALCULATING
VermilionCity_House3_EventScript_Letter_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
VermilionCity_House3_EventScript_Letter_Talk::
	msgbox VermilionCity_House3_Text_DearPippiLetter, MSGBOX_SIGN
	end

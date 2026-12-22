SaffronCity_House_MapScripts::
	.byte 0

SaffronCity_House_EventScript_Lass::
	msgbox SaffronCity_House_Text_DontLookAtMyLetter, MSGBOX_NPC
	end

SaffronCity_House_EventScript_Youngster::
	lock
	faceplayer
	lessonmenu SaffronCity_House_EventScript_Youngster_Talk, MULTICHOICE_LESSON_TALK
	msgbox SaffronCity_House_Text_YoungsterLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_HIPAA_FEDERAL_MANDATES
	goto_if_eq VAR_RESULT, FALSE, SaffronCity_House_EventScript_Youngster_Done
	goto_if_set FLAG_LESSON_REWARD_HIPAA_FEDERAL_MANDATES, SaffronCity_House_EventScript_Youngster_Done
	msgbox SaffronCity_House_Text_YoungsterReward
	giveitem ITEM_ULTRA_BALL
	setflag FLAG_LESSON_REWARD_HIPAA_FEDERAL_MANDATES
SaffronCity_House_EventScript_Youngster_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
SaffronCity_House_EventScript_Youngster_Talk::
	msgbox SaffronCity_House_Text_GettingCopycatPokeDoll, MSGBOX_NPC
	end

SaffronCity_House_EventScript_Pidgey::
	lock
	faceplayer
	waitse
	playmoncry SPECIES_PIDGEY, CRY_MODE_NORMAL
	msgbox SaffronCity_House_Text_Pidgey
	waitmoncry
	release
	end

SaffronCity_House_EventScript_Letter::
	msgbox SaffronCity_House_Text_ExplainPPUp, MSGBOX_SIGN
	end

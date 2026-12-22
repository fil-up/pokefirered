PewterCity_Museum_2F_MapScripts::
	.byte 0

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_Man::
	lock
	faceplayer
	lessonmenu PewterCity_Museum_2F_EventScript_Man_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_Museum_2F_Text_ManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_PHYSICIAN_SUPPLY
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_Man_Done
	goto_if_set FLAG_LESSON_REWARD_PHYSICIAN_SUPPLY, PewterCity_Museum_2F_EventScript_Man_Done
	msgbox PewterCity_Museum_2F_Text_ManReward
	giveitem ITEM_AWAKENING
	setflag FLAG_LESSON_REWARD_PHYSICIAN_SUPPLY
PewterCity_Museum_2F_EventScript_Man_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_Man_Talk::
	msgbox PewterCity_Museum_1F_Text_WhatsSpecialAboutMoonStone, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_OldMan::
	lock
	faceplayer
	lessonmenu PewterCity_Museum_2F_EventScript_OldMan_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_Museum_2F_Text_OldManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_CANADA_THE_SYSTEM
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_OldMan_Done
	goto_if_set FLAG_LESSON_REWARD_CANADA_THE_SYSTEM, PewterCity_Museum_2F_EventScript_OldMan_Done
	msgbox PewterCity_Museum_2F_Text_OldManReward
	giveitem ITEM_GREAT_BALL
	setflag FLAG_LESSON_REWARD_CANADA_THE_SYSTEM
PewterCity_Museum_2F_EventScript_OldMan_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_OldMan_Talk::
	msgbox PewterCity_Museum_1F_Text_BoughtColorTVForMoonLanding, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_Scientist::
	lock
	faceplayer
	lessonmenu PewterCity_Museum_2F_EventScript_Scientist_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_Museum_2F_Text_ScientistLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_AGENCY_AND_LICENSURE
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_Scientist_Done
	goto_if_set FLAG_LESSON_REWARD_AGENCY_AND_LICENSURE, PewterCity_Museum_2F_EventScript_Scientist_Done
	msgbox PewterCity_Museum_2F_Text_ScientistReward
	giveitem ITEM_ANTIDOTE
	setflag FLAG_LESSON_REWARD_AGENCY_AND_LICENSURE
PewterCity_Museum_2F_EventScript_Scientist_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_Scientist_Talk::
	msgbox PewterCity_Museum_1F_Text_RunningSpaceExhibitThisMonth, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_LittleGirl::
	lock
	faceplayer
	lessonmenu PewterCity_Museum_2F_EventScript_LittleGirl_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_Museum_2F_Text_LittleGirlLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_CANADA_TRANSFERS
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_LittleGirl_Done
	goto_if_set FLAG_LESSON_REWARD_CANADA_TRANSFERS, PewterCity_Museum_2F_EventScript_LittleGirl_Done
	msgbox PewterCity_Museum_2F_Text_LittleGirlReward
	giveitem ITEM_PARALYZE_HEAL
	setflag FLAG_LESSON_REWARD_CANADA_TRANSFERS
PewterCity_Museum_2F_EventScript_LittleGirl_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_LittleGirl_Talk::
	msgbox PewterCity_Museum_1F_Text_AskedDaddyToCatchPikachu, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_BaldingMan::
	lock
	faceplayer
	lessonmenu PewterCity_Museum_2F_EventScript_BaldingMan_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_Museum_2F_Text_BaldingManLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_CANADA_SUSTAINABILITY
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_BaldingMan_Done
	goto_if_set FLAG_LESSON_REWARD_CANADA_SUSTAINABILITY, PewterCity_Museum_2F_EventScript_BaldingMan_Done
	msgbox PewterCity_Museum_2F_Text_BaldingManReward
	giveitem ITEM_SUPER_POTION
	setflag FLAG_LESSON_REWARD_CANADA_SUSTAINABILITY
PewterCity_Museum_2F_EventScript_BaldingMan_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_BaldingMan_Talk::
	msgbox PewterCity_Museum_1F_Text_PikachuSoonIPromise, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_SpaceShuttle::
	lockall
	lessonmenu PewterCity_Museum_2F_EventScript_SpaceShuttle_Talk, MULTICHOICE_LESSON_READ
	msgbox PewterCity_Museum_2F_Text_ExhibitHospitalCompetition
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_HOSPITAL_COMPETITION
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_SpaceShuttle_Done
	goto_if_set FLAG_LESSON_REWARD_HOSPITAL_COMPETITION, PewterCity_Museum_2F_EventScript_SpaceShuttle_Done
	msgbox PewterCity_Museum_Text_ExhibitPrize
	giveitem ITEM_SUPER_POTION
	setflag FLAG_LESSON_REWARD_HOSPITAL_COMPETITION
PewterCity_Museum_2F_EventScript_SpaceShuttle_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_SpaceShuttle_Talk::
	msgbox PewterCity_Museum_1F_Text_SpaceShuttle, MSGBOX_SIGN
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_Museum_2F_EventScript_MoonStone::
	lockall
	lessonmenu PewterCity_Museum_2F_EventScript_MoonStone_Talk, MULTICHOICE_LESSON_READ
	msgbox PewterCity_Museum_2F_Text_ExhibitHospitalMoney
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_HOSPITAL_MONEY_FLOW
	goto_if_eq VAR_RESULT, FALSE, PewterCity_Museum_2F_EventScript_MoonStone_Done
	goto_if_set FLAG_LESSON_REWARD_HOSPITAL_MONEY_FLOW, PewterCity_Museum_2F_EventScript_MoonStone_Done
	msgbox PewterCity_Museum_Text_ExhibitPrize
	giveitem ITEM_ESCAPE_ROPE
	setflag FLAG_LESSON_REWARD_HOSPITAL_MONEY_FLOW
PewterCity_Museum_2F_EventScript_MoonStone_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_Museum_2F_EventScript_MoonStone_Talk::
	msgbox PewterCity_Museum_1F_Text_MeteoriteThatFellOnMtMoon, MSGBOX_SIGN
	end

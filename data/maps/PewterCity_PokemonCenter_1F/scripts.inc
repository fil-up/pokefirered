PewterCity_PokemonCenter_1F_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, PewterCity_PokemonCenter_1F_OnTransition
	map_script MAP_SCRIPT_ON_RESUME, CableClub_OnResume
	.byte 0

PewterCity_PokemonCenter_1F_OnTransition::
	setrespawn HEAL_LOCATION_PEWTER_CITY
	end

PewterCity_PokemonCenter_1F_EventScript_Nurse::
	lock
	faceplayer
	call EventScript_PkmnCenterNurse
	release
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
PewterCity_PokemonCenter_1F_EventScript_Gentleman::
	lock
	faceplayer
	lessonmenu PewterCity_PokemonCenter_1F_EventScript_Gentleman_Talk, MULTICHOICE_LESSON_TALK
	msgbox PewterCity_PokemonCenter_1F_Text_GentlemanLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_STOCHASTIC_RESERVING
	goto_if_eq VAR_RESULT, FALSE, PewterCity_PokemonCenter_1F_EventScript_Gentleman_Done
	goto_if_set FLAG_LESSON_REWARD_STOCHASTIC_RESERVING, PewterCity_PokemonCenter_1F_EventScript_Gentleman_Done
	msgbox PewterCity_PokemonCenter_1F_Text_GentlemanReward
	giveitem ITEM_AWAKENING
	setflag FLAG_LESSON_REWARD_STOCHASTIC_RESERVING
PewterCity_PokemonCenter_1F_EventScript_Gentleman_Done::
	release
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
PewterCity_PokemonCenter_1F_EventScript_Gentleman_Talk::
	msgbox PewterCity_PokemonCenter_1F_Text_TeamRocketMtMoonImOnPhone, MSGBOX_NPC
	end

PewterCity_PokemonCenter_1F_EventScript_Jigglypuff::
	lock
	faceplayer
	fadeoutbgm 0
	playbgm MUS_JIGGLYPUFF, 0
	message PewterCity_PokemonCenter_1F_Text_Jigglypuff
	waitmessage
	delay 455
	playbgm MUS_POKE_CENTER, 1
	release
	end

PewterCity_PokemonCenter_1F_EventScript_Youngster::
	msgbox PewterCity_PokemonCenter_1F_Text_WhenJiggylypuffSingsMonsGetDrowsy, MSGBOX_NPC
	end

PewterCity_PokemonCenter_1F_EventScript_GBAKid1::
	lock
	msgbox PewterCity_PokemonCenter_1F_Text_TradingMyClefairyForPikachu
	release
	end

PewterCity_PokemonCenter_1F_EventScript_GBAKid2::
	msgbox PewterCity_PokemonCenter_1F_Text_TradingPikachuWithKid, MSGBOX_NPC
	end

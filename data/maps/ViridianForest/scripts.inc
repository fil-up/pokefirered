ViridianForest_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, ViridianForest_OnTransition
	.byte 0

ViridianForest_OnTransition::
	setworldmapflag FLAG_WORLD_MAP_VIRIDIAN_FOREST
	end

ViridianForest_EventScript_Youngster::
	msgbox ViridianForest_Text_FriendsItchingToBattle, MSGBOX_NPC
	end

ViridianForest_EventScript_Boy::
	msgbox ViridianForest_Text_RanOutOfPokeBalls, MSGBOX_NPC
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
ViridianForest_EventScript_TrainerTips1::
	lockall
	lessonmenu ViridianForest_EventScript_TrainerTips1_Talk, MULTICHOICE_LESSON_READ
	msgbox ViridianForest_Text_TrainerTips1Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_WHAT_MOVES_THE_LAGS
	goto_if_eq VAR_RESULT, FALSE, ViridianForest_EventScript_TrainerTips1_Done
	goto_if_set FLAG_LESSON_REWARD_WHAT_MOVES_THE_LAGS, ViridianForest_EventScript_TrainerTips1_Done
	msgbox ViridianForest_Text_LessonPrize
	giveitem ITEM_POTION
	setflag FLAG_LESSON_REWARD_WHAT_MOVES_THE_LAGS
ViridianForest_EventScript_TrainerTips1_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
ViridianForest_EventScript_TrainerTips1_Talk::
	msgbox ViridianForest_Text_AvoidGrassyAreasWhenWeak, MSGBOX_SIGN
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
ViridianForest_EventScript_TrainerTips2::
	lockall
	lessonmenu ViridianForest_EventScript_TrainerTips2_Talk, MULTICHOICE_LESSON_READ
	msgbox ViridianForest_Text_TrainerTips2Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_RESERVE_CELLS_AND_LAE
	goto_if_eq VAR_RESULT, FALSE, ViridianForest_EventScript_TrainerTips2_Done
	goto_if_set FLAG_LESSON_REWARD_RESERVE_CELLS_AND_LAE, ViridianForest_EventScript_TrainerTips2_Done
	msgbox ViridianForest_Text_LessonPrize
	giveitem ITEM_POKE_BALL
	setflag FLAG_LESSON_REWARD_RESERVE_CELLS_AND_LAE
ViridianForest_EventScript_TrainerTips2_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
ViridianForest_EventScript_TrainerTips2_Talk::
	msgbox ViridianForest_Text_UseAntidoteForPoison, MSGBOX_SIGN
	end

ViridianForest_EventScript_TrainerTips3::
	msgbox ViridianForest_Text_ContactOakViaPCToRatePokedex, MSGBOX_SIGN
	end

@ Quiz hack: a GH 201-U lesson. The first pass of its check question earns an item.
ViridianForest_EventScript_TrainerTips4::
	lockall
	lessonmenu ViridianForest_EventScript_TrainerTips4_Talk, MULTICHOICE_LESSON_READ
	msgbox ViridianForest_Text_TrainerTips4Lesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_RESERVE_METHODS
	goto_if_eq VAR_RESULT, FALSE, ViridianForest_EventScript_TrainerTips4_Done
	goto_if_set FLAG_LESSON_REWARD_RESERVE_METHODS, ViridianForest_EventScript_TrainerTips4_Done
	msgbox ViridianForest_Text_LessonPrize
	giveitem ITEM_PARALYZE_HEAL
	setflag FLAG_LESSON_REWARD_RESERVE_METHODS
ViridianForest_EventScript_TrainerTips4_Done::
	releaseall
	end

@ Quiz hack: the original script, reached from TALK or READ on the lesson menu.
ViridianForest_EventScript_TrainerTips4_Talk::
	msgbox ViridianForest_Text_CantCatchOwnedMons, MSGBOX_SIGN
	end

ViridianForest_EventScript_TrainerTips5::
	msgbox ViridianForest_Text_WeakenMonsBeforeCapture, MSGBOX_SIGN
	end

ViridianForest_EventScript_ExitSign::
	msgbox ViridianForest_Text_LeavingViridianForest, MSGBOX_SIGN
	end

ViridianForest_EventScript_Rick::
	trainerbattle_single TRAINER_BUG_CATCHER_RICK, ViridianForest_Text_RickIntro, ViridianForest_Text_RickDefeat
	msgbox ViridianForest_Text_RickPostBattle, MSGBOX_AUTOCLOSE
	end

ViridianForest_EventScript_Doug::
	trainerbattle_single TRAINER_BUG_CATCHER_DOUG, ViridianForest_Text_DougIntro, ViridianForest_Text_DougDefeat
	msgbox ViridianForest_Text_DougPostBattle, MSGBOX_AUTOCLOSE
	end

ViridianForest_EventScript_Sammy::
	trainerbattle_single TRAINER_BUG_CATCHER_SAMMY, ViridianForest_Text_SammyIntro, ViridianForest_Text_SammyDefeat
	msgbox ViridianForest_Text_SammyPostBattle, MSGBOX_AUTOCLOSE
	end

ViridianForest_EventScript_Anthony::
	trainerbattle_single TRAINER_BUG_CATCHER_ANTHONY, ViridianForest_Text_AnthonyIntro, ViridianForest_Text_AnthonyDefeat
	msgbox ViridianForest_Text_AnthonyPostBattle, MSGBOX_AUTOCLOSE
	end

ViridianForest_EventScript_Charlie::
	trainerbattle_single TRAINER_BUG_CATCHER_CHARLIE, ViridianForest_Text_CharlieIntro, ViridianForest_Text_CharlieDefeat
	msgbox ViridianForest_Text_CharliePostBattle, MSGBOX_AUTOCLOSE
	end

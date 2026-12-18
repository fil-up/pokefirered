Route18_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, Route18_OnTransition
	map_script MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE, Route18_OnWarp
	.byte 0

Route18_OnTransition::
	call_if_eq VAR_MAP_SCENE_ROUTE16, 1, Route18_OnTransitionCyclingRoad
	end

Route18_OnTransitionCyclingRoad::
	setflag FLAG_SYS_ON_CYCLING_ROAD
	return

Route18_OnWarp::
	map_script_2 VAR_MAP_SCENE_ROUTE16, 1, Route18_OnWarpCyclingRoad
	.2byte 0

Route18_OnWarpCyclingRoad::
	special ForcePlayerOntoBike
	end

Route18_EventScript_RouteSign::
	lockall
	msgbox Route18_Text_RouteSignLesson
	closemessage
	goto_if_questlog EventScript_ReleaseEnd
	showlesson LESSON_BENEFITS_WAIVERS
	goto_if_eq VAR_RESULT, FALSE, Route18_EventScript_RouteSign_Done
	goto_if_set FLAG_LESSON_REWARD_BENEFITS_WAIVERS, Route18_EventScript_RouteSign_Done
	msgbox Route18_Text_RouteSignReward
	giveitem ITEM_ULTRA_BALL
	setflag FLAG_LESSON_REWARD_BENEFITS_WAIVERS
Route18_EventScript_RouteSign_Done::
	releaseall
	end

Route18_EventScript_CyclingRoadSign::
	msgbox Route18_Text_CyclingRoadSign, MSGBOX_SIGN
	end

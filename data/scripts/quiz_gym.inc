@ Gym challenge rules for the quiz hack (see src/quiz/gym_lock.c).
@ Entry: warn the player before the doors lock behind them.
@ Exit: the door stays shut until the badge is earned; offer a forfeit
@ (a normal whiteout) so the player can never get stuck inside.

QuizGym_EventScript_ConfirmEntry::
	lockall
	textcolor NPC_TEXT_COLOR_NEUTRAL
	msgbox QuizGym_Text_ConfirmEntry, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, QuizGym_EventScript_Release
	closemessage
	special QuizGym_DoEntryWarp
	waitstate
	end

QuizGym_EventScript_ExitLocked::
	lockall
	textcolor NPC_TEXT_COLOR_NEUTRAL
	@ YES is the safe answer, so mashing A never forfeits.
	msgbox QuizGym_Text_DoorsLocked, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, QuizGym_EventScript_Release
	msgbox QuizGym_Text_ConfirmForfeit, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, QuizGym_EventScript_Release
	msgbox QuizGym_Text_Forfeited
	goto EventScript_FieldWhiteOutFade
	end

QuizGym_EventScript_Release::
	closemessage
	releaseall
	end

QuizGym_Text_ConfirmEntry::
	.string "GYM CHALLENGE RULES\p"
	.string "Once you step inside, the doors\n"
	.string "lock behind you.\p"
	.string "No leaving and no healing until\n"
	.string "you beat the GYM LEADER.\p"
	.string "If your team faints, you go back\n"
	.string "to a POKéMON CENTER.\p"
	.string "Start the challenge?$"

QuizGym_Text_DoorsLocked::
	.string "The doors are locked until you\n"
	.string "beat the GYM LEADER.\p"
	.string "Keep going with the challenge?$"

QuizGym_Text_ConfirmForfeit::
	.string "Give up? Your team will black out\n"
	.string "and wake up at a POKéMON CENTER.$"

QuizGym_Text_Forfeited::
	.string "{PLAYER} gave up on the GYM\n"
	.string "challenge…$"

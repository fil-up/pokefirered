#ifndef GUARD_QUIZ_TIMER_H
#define GUARD_QUIZ_TIMER_H

#include "global.h"

// Timed questions (Phase 16, Step 3b)
//
// While a question is waiting for an answer, the active Pokemon loses HP in
// real time. A full HP bar lasts one "time budget"; when HP runs out the
// Pokemon uses STRUGGLE and faints. The budget grows with the amount of text
// in the question, so long questions leave more time to read.
//
// Emulator fast-forward: the game only sees frames, so the player tells it the
// speed they play at (OPTION menu, "EMU SPEED"). The budget is stretched by
// that factor so it is always measured in the player's own seconds.

// Seconds a full HP bar lasts on a question with no text at all.
#define QUIZ_TIMER_BASE_SECONDS      70
// Extra seconds per character of question + answer text (1 second per N chars).
#define QUIZ_TIMER_CHARS_PER_SECOND  6
// Longest budget for any question.
#define QUIZ_TIMER_MAX_SECONDS       200
// Tuned on the 885 questions in the ROM (question + four answers: median 300
// characters): the median question gets 120 seconds (Phil, 2026-12-18: about
// half an exam point at 3.5 minutes a point, pushed a little), the shortest
// about 85, nine out of ten get under 150.

// Inside a locked gym HP never comes back, so the whole team's HP is one time
// bank for every question in the building. The clock is stretched per gym so
// that a full team of this many Pokemon gets one normal question clock for
// every question the gym asks (its trainers' and leader's Pokemon times the
// questions each takes): stretch = questions in the gym / team size.
// Pewter asks 12 questions, so its clock runs 2x slower; Viridian asks 65,
// so 10.8x. Phil, 2026-12-18: 2x felt right at Pewter, scale it per gym.
#define QUIZ_TIMER_GYM_TEAM_SIZE     6
// The stretch never goes below this (in tenths: 20 = 2.0x).
#define QUIZ_TIMER_GYM_MIN_STRETCH   20

// A right answer locked in within the first 1/N of the question's normal
// clock (not the stretched gym clock) is a critical hit: double damage.
// 4 = the first quarter, about 30 seconds on a typical question.
#define QUIZ_CRIT_TIME_DIVISOR 4

// A wrong answer costs max HP / this twice over: once when the Pokemon hurts
// itself in confusion, once when the foe's move lands.
#define QUIZ_WRONG_ANSWER_HP_DIVISOR 8
// In multi-question trainer fights (gyms and the League): after this many
// wrong answers in a row the foe's trainer uses a FULL RESTORE instead of
// attacking, which wipes the progress on the current Pokemon. 0 turns it off.
#define QUIZ_FULL_RESTORE_WRONG_STREAK 2

#define QUIZ_FOE_HIT_HP_DIVISOR      8

// Emulator speed is stored in tenths: 10 = 1.0x, 23 = 2.3x.
#define QUIZ_EMU_SPEED_MIN  10
#define QUIZ_EMU_SPEED_MAX  80

void QuizTimer_Reset(void);
void QuizTimer_Arm(void);
void QuizTimer_Stop(void);
bool8 QuizTimer_Tick(u8 battler);
u16 QuizTimer_GetBudgetSeconds(void);
u16 QuizTimer_GetGymStretch(void);
bool8 QuizTimer_WasAnswerFast(void);

u8 QuizTimer_GetEmuSpeed(void);
void QuizTimer_SetEmuSpeed(u8 tenths);

// Music at fast-forward (see src/quiz/music_speed.c). Set to FALSE to slow
// the tempo only and leave the pitch alone.
#define QUIZ_MUSIC_FIX_PITCH TRUE
void QuizMusic_Update(void);
bool8 QuizMusic_IsPitchShifted(void);

#endif // GUARD_QUIZ_TIMER_H

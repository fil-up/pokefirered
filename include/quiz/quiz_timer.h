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
#define QUIZ_TIMER_BASE_SECONDS      105
// Extra seconds per character of question + answer text (1 second per N chars).
#define QUIZ_TIMER_CHARS_PER_SECOND  4
// Longest budget for any question.
#define QUIZ_TIMER_MAX_SECONDS       300
// Tuned on the 885 questions in the ROM (question + four answers: median 300
// characters): the median question gets 180 seconds, the shortest about 130,
// nine out of ten get under 225.

// Inside a locked gym HP never comes back, so the whole team's HP is one time
// bank for every question in the building. The clock runs this many times
// slower there (3 = a full bar lasts about 9 minutes instead of 3). Set to 1
// for the same clock everywhere.
#define QUIZ_TIMER_GYM_MULTIPLIER    3

// A wrong answer costs max HP / this.
#define QUIZ_WRONG_ANSWER_HP_DIVISOR 4

// Emulator speed is stored in tenths: 10 = 1.0x, 23 = 2.3x.
#define QUIZ_EMU_SPEED_MIN  10
#define QUIZ_EMU_SPEED_MAX  80

void QuizTimer_Reset(void);
void QuizTimer_Arm(void);
void QuizTimer_Stop(void);
bool8 QuizTimer_Tick(u8 battler);
u16 QuizTimer_GetBudgetSeconds(void);

u8 QuizTimer_GetEmuSpeed(void);
void QuizTimer_SetEmuSpeed(u8 tenths);

#endif // GUARD_QUIZ_TIMER_H

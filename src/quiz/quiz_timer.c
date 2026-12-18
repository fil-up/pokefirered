#include "global.h"
#include "battle.h"
#include "battle_interface.h"
#include "battle_gfx_sfx_util.h"
#include "main.h"
#include "pokemon.h"
#include "quiz/quiz.h"
#include "quiz/quiz_timer.h"
#include "quiz/gym_lock.h"
#include "quiz/trainer_scaling.h"

// GBA refresh rate is 59.7275 Hz
#define FRAMES_PER_100_SECONDS 5973

struct QuizTimer
{
    u32 lastFrame;   // gMain.vblankCounter2 at the last tick
    u32 acc;         // max HP x frames not yet turned into lost HP (always below the budget between ticks)
    bool8 armed;     // TRUE while a question is waiting for an answer
    u32 elapsed;     // frames this question has been on the clock (kept after the answer)
};

static EWRAM_DATA struct QuizTimer sTimer = {0};

u8 QuizTimer_GetEmuSpeed(void)
{
    // Stored as an offset from 1.0x so that old saves (0) mean normal speed.
    u8 tenths = gSaveBlock1Ptr->quizDataV2.emuSpeed + QUIZ_EMU_SPEED_MIN;

    if (tenths > QUIZ_EMU_SPEED_MAX)
        tenths = QUIZ_EMU_SPEED_MIN;
    return tenths;
}

void QuizTimer_SetEmuSpeed(u8 tenths)
{
    if (tenths < QUIZ_EMU_SPEED_MIN || tenths > QUIZ_EMU_SPEED_MAX)
        tenths = QUIZ_EMU_SPEED_MIN;
    gSaveBlock1Ptr->quizDataV2.emuSpeed = tenths - QUIZ_EMU_SPEED_MIN;
}

void QuizTimer_Reset(void)
{
    sTimer.armed = FALSE;
    sTimer.acc = 0;
    sTimer.lastFrame = 0;
    sTimer.elapsed = 0;
}

// Start the clock for the question on screen. Does nothing if it is already
// running, so re-opening the command menu (bag, party, a switch) neither
// pauses nor restarts it.
void QuizTimer_Arm(void)
{
    if (sTimer.armed)
        return;
    sTimer.armed = TRUE;
    sTimer.acc = 0;
    sTimer.elapsed = 0;
    sTimer.lastFrame = gMain.vblankCounter2;
}

void QuizTimer_Stop(void)
{
    sTimer.armed = FALSE;
    sTimer.acc = 0;
}

// How much slower the clock runs here, in tenths (10 = normal speed).
// Outside a locked gym it is 10. Inside, it depends on how many questions
// the gym asks in total (see quiz_timer.h).
u16 QuizTimer_GetGymStretch(void)
{
    u8 gymId = QuizGym_GetLockedGymId();
    u16 stretch;

    if (gymId == 0)
        return 10;
    stretch = Quiz_GetGymTotalQuestions(gymId) * 10 / QUIZ_TIMER_GYM_TEAM_SIZE;
    if (stretch < QUIZ_TIMER_GYM_MIN_STRETCH)
        stretch = QUIZ_TIMER_GYM_MIN_STRETCH;
    return stretch;
}

// The question's normal clock in seconds, before any gym stretch.
static u32 GetQuestionSeconds(void)
{
    u32 seconds = QUIZ_TIMER_BASE_SECONDS + Quiz_GetCurrentQuestionLength() / QUIZ_TIMER_CHARS_PER_SECOND;

    if (seconds > QUIZ_TIMER_MAX_SECONDS)
        seconds = QUIZ_TIMER_MAX_SECONDS;
    return seconds;
}

// Seconds (in the player's time) that a full HP bar lasts on this question.
u16 QuizTimer_GetBudgetSeconds(void)
{
    return GetQuestionSeconds() * QuizTimer_GetGymStretch() / 10;
}

// Player seconds to game frames: seconds * 59.7275 * emulator speed
static u32 SecondsToFrames(u32 seconds)
{
    u32 frames = seconds * FRAMES_PER_100_SECONDS / 100;

    frames = frames * QuizTimer_GetEmuSpeed() / 10;
    if (frames == 0)
        frames = 1;
    return frames;
}

static u32 GetBudgetFrames(void)
{
    return SecondsToFrames(QuizTimer_GetBudgetSeconds());
}

// TRUE if the question on the clock was (or is being) answered within the
// first 1/QUIZ_CRIT_TIME_DIVISOR of its normal clock. Call it before the
// current question is swapped for the next one.
bool8 QuizTimer_WasAnswerFast(void)
{
    return sTimer.elapsed * QUIZ_CRIT_TIME_DIVISOR <= SecondsToFrames(GetQuestionSeconds());
}

// Call every frame while the player is choosing. Drains the HP of `battler`
// for the frames that passed since the last call (time spent in the bag or
// party screen counts too). Returns TRUE when the HP has run out: the caller
// must then submit the turn, and the Pokemon will use STRUGGLE and faint.
bool8 QuizTimer_Tick(u8 battler)
{
    u32 now, delta, budget, loss;
    u16 hp, maxHP;
    struct Pokemon *mon;
    bool8 timedOut = FALSE;

    if (!sTimer.armed || !Quiz_IsAwaitingAnswer())
        return FALSE;

    now = gMain.vblankCounter2;
    delta = (now >= sTimer.lastFrame) ? now - sTimer.lastFrame : 0;
    sTimer.lastFrame = now;
    if (delta == 0)
        return FALSE;
    sTimer.elapsed += delta;

    hp = gBattleMons[battler].hp;
    maxHP = gBattleMons[battler].maxHP;
    if (hp == 0 || maxHP == 0)
        return FALSE;

    budget = GetBudgetFrames();
    if (delta > budget)
        delta = budget;

    // Exact: the HP bar loses maxHP over `budget` frames. (A fixed-point
    // rate per frame rounds badly on the long gym clocks.)
    sTimer.acc += (u32)maxHP * delta;
    loss = sTimer.acc / budget;
    if (loss == 0)
        return FALSE;
    sTimer.acc -= loss * budget;

    if (loss >= hp)
    {
        // Leave 1 HP on screen; STRUGGLE's recoil takes the last point.
        hp = 1;
        timedOut = TRUE;
    }
    else
    {
        hp -= loss;
    }

    if (hp != gBattleMons[battler].hp)
    {
        mon = &gPlayerParty[gBattlerPartyIndexes[battler]];
        gBattleMons[battler].hp = hp;
        SetMonData(mon, MON_DATA_HP, &hp);
        UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], mon, HEALTHBOX_HEALTH_BAR);
        UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], mon, HEALTHBOX_CURRENT_HP);
        HandleLowHpMusicChange(mon, battler);
    }

    if (timedOut)
    {
        QuizTimer_Stop();
        Quiz_SetTimedOut();
    }
    return timedOut;
}

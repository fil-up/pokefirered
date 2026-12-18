#include "global.h"
#include "battle.h"
#include "battle_interface.h"
#include "battle_gfx_sfx_util.h"
#include "main.h"
#include "pokemon.h"
#include "quiz/quiz.h"
#include "quiz/quiz_timer.h"
#include "quiz/gym_lock.h"

// GBA refresh rate is 59.7275 Hz
#define FRAMES_PER_100_SECONDS 5973

struct QuizTimer
{
    u32 lastFrame;   // gMain.vblankCounter2 at the last tick
    u32 acc;         // HP owed, 16.16 fixed point (only the fraction is kept between ticks)
    bool8 armed;     // TRUE while a question is waiting for an answer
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
    sTimer.lastFrame = gMain.vblankCounter2;
}

void QuizTimer_Stop(void)
{
    sTimer.armed = FALSE;
    sTimer.acc = 0;
}

// Seconds (in the player's time) that a full HP bar lasts on this question.
u16 QuizTimer_GetBudgetSeconds(void)
{
    u32 seconds = QUIZ_TIMER_BASE_SECONDS + Quiz_GetCurrentQuestionLength() / QUIZ_TIMER_CHARS_PER_SECOND;

    if (seconds > QUIZ_TIMER_MAX_SECONDS)
        seconds = QUIZ_TIMER_MAX_SECONDS;
    if (QuizGym_IsPlayerLockedIn())
        seconds *= QUIZ_TIMER_GYM_MULTIPLIER;
    return seconds;
}

static u32 GetBudgetFrames(void)
{
    // seconds * 59.7275 * emulator speed
    u32 frames = (u32)QuizTimer_GetBudgetSeconds() * FRAMES_PER_100_SECONDS / 100;

    frames = frames * QuizTimer_GetEmuSpeed() / 10;
    if (frames == 0)
        frames = 1;
    return frames;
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

    hp = gBattleMons[battler].hp;
    maxHP = gBattleMons[battler].maxHP;
    if (hp == 0 || maxHP == 0)
        return FALSE;

    budget = GetBudgetFrames();
    if (delta > budget)
        delta = budget;

    sTimer.acc += (((u32)maxHP << 16) / budget) * delta;
    loss = sTimer.acc >> 16;
    if (loss == 0)
        return FALSE;
    sTimer.acc &= 0xFFFF;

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

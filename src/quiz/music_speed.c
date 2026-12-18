#include "global.h"
#include "gba/m4a_internal.h"
#include "m4a.h"
#include "quiz/quiz_timer.h"

// Music at emulator fast-forward (Phase 16, Step 3b)
//
// An emulator running at 2.3x plays the music 2.3 times faster and (on mGBA
// and most others) about 14 semitones higher. When the player has told the
// game their speed (OPTION menu, EMU SPEED), the background music is played
// that much slower and lower, so after the emulator speeds it up it sounds
// like the original. Sound effects, jingles and cries are left alone.
//
// Limits: the Game Boy style square and wave channels cannot play below
// C2, so at high speeds their lowest notes play an octave up instead (see
// MidiKeyToCgbFreq in src/m4a.c).

// Pitch shift for each speed, in 1/256 semitones: -12 * log2(speed) * 256.
// Index 0 is 1.0x, one entry per 0.1x.
static const s16 sPitchForSpeed[QUIZ_EMU_SPEED_MAX - QUIZ_EMU_SPEED_MIN + 1] =
{
        0,  -422,  -808, -1163, -1491, -1797, -2083, -2352, -2605, -2845,
    -3072, -3288, -3494, -3691, -3880, -4061, -4235, -4402, -4563, -4719,
    -4869, -5014, -5155, -5291, -5424, -5552, -5677, -5798, -5917, -6032,
    -6144, -6253, -6360, -6465, -6566, -6666, -6763, -6859, -6952, -7043,
    -7133, -7221, -7307, -7391, -7474, -7555, -7635, -7714, -7791, -7867,
    -7941, -8014, -8086, -8157, -8227, -8296, -8363, -8430, -8496, -8560,
    -8624, -8687, -8749, -8810, -8870, -8930, -8989, -9047, -9104, -9160,
    -9216,
};

// Called once a frame from the main loop. A new song resets its own tempo
// scale and pitch shift, so this simply puts them back whenever they differ.
// At 1.0x both targets are the engine defaults and nothing is ever written.
void QuizMusic_Update(void)
{
    struct MusicPlayerInfo *mplayInfo = &gMPlayInfo_BGM;
    struct MusicPlayerTrack *track;
    u8 speed;
    u16 tempo;
    s16 pitch;
    s32 i;

    if (gSaveBlock1Ptr == NULL || mplayInfo->ident != ID_NUMBER)
        return;

    speed = QuizTimer_GetEmuSpeed();
    tempo = 0x100 * QUIZ_EMU_SPEED_MIN / speed;
    if (mplayInfo->tempoU != tempo)
        m4aMPlayTempoControl(mplayInfo, tempo);

#if QUIZ_MUSIC_FIX_PITCH
    pitch = sPitchForSpeed[speed - QUIZ_EMU_SPEED_MIN];
#else
    pitch = 0;
#endif
    track = mplayInfo->tracks;
    for (i = mplayInfo->trackCount; i > 0; i--, track++)
    {
        if ((track->flags & MPT_FLG_EXIST)
         && (track->keyShiftX != (s8)(pitch >> 8) || track->pitX != (u8)pitch))
        {
            m4aMPlayPitchControl(mplayInfo, 0xFFFF, pitch);
            break;
        }
    }
}

// TRUE while music is being pitched down. The Game Boy style channels use
// this to fold notes that fall below their range up an octave.
bool8 QuizMusic_IsPitchShifted(void)
{
#if QUIZ_MUSIC_FIX_PITCH
    if (gSaveBlock1Ptr == NULL)
        return FALSE;
    return QuizTimer_GetEmuSpeed() > QUIZ_EMU_SPEED_MIN;
#else
    return FALSE;
#endif
}

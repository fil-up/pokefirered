#include "global.h"
#include "gflib.h"
#include "decompress.h"
#include "event_data.h"
#include "menu.h"
#include "new_menu_helpers.h"
#include "overworld.h"
#include "quest_log.h"
#include "scanline_effect.h"
#include "script.h"
#include "task.h"
#include "constants/songs.h"
#include "quiz/lesson_viewer.h"

// See include/quiz/lesson_viewer.h for the design and the controls.

#define LESSON_MAX_TILES  600
#define LESSON_TILES_SIZE (LESSON_MAX_TILES * 32) // 4bpp tiles
#define LESSON_MAP_WIDTH  30
#define LESSON_MAP_HEIGHT 20

#define BG_CARD 0

enum
{
    VIEW_DECK,          // browsing the main deck
    VIEW_DETAIL,        // A pressed on a card with a detail image
    VIEW_RECAP,         // SELECT pressed
    VIEW_RESULT_RIGHT,  // check answered correctly
    VIEW_RESULT_WRONG,  // check answered incorrectly
};

struct LessonViewer
{
    const struct Lesson *lesson;
    MainCallback exitCallback;
    u16 lessonId;
    u8 card;
    u8 view;
    u8 initState;
    bool8 passed;
    u16 tilemapBuffer[0x400];
    u16 mapBuffer[LESSON_MAP_WIDTH * LESSON_MAP_HEIGHT];
    u8 tileBuffer[LESSON_TILES_SIZE];
};

static EWRAM_DATA struct LessonViewer *sViewer = NULL;
static EWRAM_DATA u16 sPendingLessonId = 0;
static EWRAM_DATA MainCallback sPendingExitCallback = NULL;

static void CB2_InitLessonViewer(void);
static void CB2_LessonViewer(void);
static void VBlankCB_LessonViewer(void);
static void Task_LessonViewerInit(u8 taskId);
static void Task_LessonViewerInput(u8 taskId);
static void Task_LessonViewerExit(u8 taskId);
static void ShowImage(u8 imageId);
static void ShowCurrentCard(void);

static const u16 sLessonCardsPal[] = INCBIN_U16("graphics/lessons/cards.gbapal");

#include "../data/lessons_gen.h"

static const struct BgTemplate sBgTemplates[] =
{
    {
        .bg = BG_CARD,
        .charBaseIndex = 0,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0,
    },
};

// ---------------------------------------------------------------------------
// Entry points
// ---------------------------------------------------------------------------

void OpenLessonViewer(u16 lessonId, MainCallback exitCallback)
{
    if (lessonId >= LESSON_COUNT)
        lessonId = 0;
    sPendingLessonId = lessonId;
    sPendingExitCallback = exitCallback;
    gSpecialVar_Result = FALSE;
    SetMainCallback2(CB2_InitLessonViewer);
}

// Runs on the first frame we own, so the field's tasks are only torn down once
// the script engine has finished its own frame.
static void CB2_InitLessonViewer(void)
{
    SetVBlankCallback(NULL);
    ResetTasks();
    sViewer = AllocZeroed(sizeof(*sViewer));
    sViewer->lessonId = sPendingLessonId;
    sViewer->lesson = &sLessons[sPendingLessonId];
    sViewer->exitCallback = sPendingExitCallback;
    sViewer->view = VIEW_DECK;
    CreateTask(Task_LessonViewerInit, 0);
    SetMainCallback2(CB2_LessonViewer);
}

void ShowLesson(void)
{
    QuestLog_CutRecording();
    LockPlayerFieldControls();
    OpenLessonViewer(gSpecialVar_0x8004, CB2_ReturnToFieldContinueScriptPlayMapMusic);
}

static void CB2_LessonViewer(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void VBlankCB_LessonViewer(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

// ---------------------------------------------------------------------------
// Setup / teardown
// ---------------------------------------------------------------------------

static void InitScreen(void)
{
    DmaClearLarge16(3, (void *)VRAM, VRAM_SIZE, 0x1000);
    DmaClear32(3, (void *)OAM, OAM_SIZE);
    DmaClear16(3, (void *)PLTT, PLTT_SIZE);
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    ResetSpriteData();
    ResetPaletteFade();
    FreeAllSpritePalettes();
    ScanlineEffect_Stop();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, sBgTemplates, ARRAY_COUNT(sBgTemplates));
    ChangeBgX(BG_CARD, 0, BG_COORD_SET);
    ChangeBgY(BG_CARD, 0, BG_COORD_SET);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON);
    SetBgTilemapBuffer(BG_CARD, sViewer->tilemapBuffer);
    FillBgTilemapBufferRect_Palette0(BG_CARD, 0, 0, 0, 32, 32);
    LoadPalette(sLessonCardsPal, BG_PLTT_ID(0), sizeof(sLessonCardsPal));
    ShowBg(BG_CARD);
}

static void Task_LessonViewerInit(u8 taskId)
{
    switch (sViewer->initState)
    {
    case 0:
        InitScreen();
        break;
    case 1:
        ShowCurrentCard();
        break;
    case 2:
        BlendPalettes(PALETTES_ALL, 16, RGB_BLACK);
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
        SetVBlankCallback(VBlankCB_LessonViewer);
        break;
    default:
        if (gPaletteFade.active)
            return;
        gTasks[taskId].func = Task_LessonViewerInput;
        return;
    }
    sViewer->initState++;
}

static void BeginExit(u8 taskId)
{
    PlaySE(SE_PC_OFF);
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    gTasks[taskId].func = Task_LessonViewerExit;
}

static void Task_LessonViewerExit(u8 taskId)
{
    MainCallback exitCallback;

    if (gPaletteFade.active)
        return;
    gSpecialVar_Result = sViewer->passed;
    exitCallback = sViewer->exitCallback;
    DestroyTask(taskId);
    SetVBlankCallback(NULL);
    UnsetBgTilemapBuffer(BG_CARD);
    FREE_AND_SET_NULL(sViewer);
    SetMainCallback2(exitCallback);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

// Decompresses one card and queues it for the next VBlank. Tiles and tilemap
// total ~21 KB, under the DMA manager's 40 KB per-frame budget, so the card
// swaps in a single frame.
static void ShowImage(u8 imageId)
{
    const struct LessonImage *image = &sViewer->lesson->images[imageId];
    u32 tilesSize = GetDecompressedDataSize((const u8 *)image->tiles);

    if (tilesSize > LESSON_TILES_SIZE)
        tilesSize = LESSON_TILES_SIZE;
    LZ77UnCompWram(image->tiles, sViewer->tileBuffer);
    LZ77UnCompWram(image->tilemap, sViewer->mapBuffer);
    LoadBgTiles(BG_CARD, sViewer->tileBuffer, tilesSize, 0);
    CopyToBgTilemapBufferRect(BG_CARD, sViewer->mapBuffer, 0, 0, LESSON_MAP_WIDTH, LESSON_MAP_HEIGHT);
    CopyBgTilemapBufferToVram(BG_CARD);
}

static void ShowCurrentCard(void)
{
    sViewer->view = VIEW_DECK;
    ShowImage(sViewer->lesson->cards[sViewer->card].image);
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

static void GoToCard(u8 card, u16 se)
{
    if (card == sViewer->card && sViewer->view == VIEW_DECK)
        return;
    sViewer->card = card;
    PlaySE(se);
    ShowCurrentCard();
}

static void NextCard(void)
{
    if (sViewer->card + 1 < sViewer->lesson->numCards)
        GoToCard(sViewer->card + 1, SE_SELECT);
}

static void PrevCard(void)
{
    if (sViewer->card > 0)
        GoToCard(sViewer->card - 1, SE_SELECT);
}

// R: first card of the next ladder level.
static void NextLevel(void)
{
    const struct Lesson *lesson = sViewer->lesson;
    u8 level = lesson->cards[sViewer->card].level;
    u8 i;

    for (i = sViewer->card + 1; i < lesson->numCards; i++)
    {
        if (lesson->cards[i].level != level)
        {
            GoToCard(i, SE_DEX_PAGE);
            return;
        }
    }
}

// L: start of this level, or the start of the previous level if already there.
static void PrevLevel(void)
{
    const struct Lesson *lesson = sViewer->lesson;
    u8 i = sViewer->card;
    u8 level = lesson->cards[i].level;

    while (i > 0 && lesson->cards[i - 1].level == level)
        i--;
    if (i == sViewer->card && i > 0)
    {
        i--;
        level = lesson->cards[i].level;
        while (i > 0 && lesson->cards[i - 1].level == level)
            i--;
    }
    GoToCard(i, SE_DEX_PAGE);
}

static void AnswerCheck(u8 answer)
{
    const struct LessonCard *card = &sViewer->lesson->cards[sViewer->card];

    if (answer == card->answer)
    {
        sViewer->passed = TRUE;
        sViewer->view = VIEW_RESULT_RIGHT;
        PlaySE(SE_SUCCESS);
        ShowImage(card->rightImage);
    }
    else
    {
        sViewer->view = VIEW_RESULT_WRONG;
        PlaySE(SE_FAILURE);
        ShowImage(card->wrongImage);
    }
}

static void HandleDeckInput(u8 taskId)
{
    const struct Lesson *lesson = sViewer->lesson;
    const struct LessonCard *card = &lesson->cards[sViewer->card];

    if (JOY_NEW(B_BUTTON))
    {
        BeginExit(taskId);
    }
    else if (JOY_NEW(SELECT_BUTTON) && lesson->recapImage != LESSON_NO_IMAGE)
    {
        sViewer->view = VIEW_RECAP;
        PlaySE(SE_DEX_PAGE);
        ShowImage(lesson->recapImage);
    }
    else if (JOY_NEW(L_BUTTON))
    {
        PrevLevel();
    }
    else if (JOY_NEW(R_BUTTON))
    {
        NextLevel();
    }
    else if (card->type == LESSON_CARD_CHECK)
    {
        if (JOY_NEW(DPAD_UP))
            AnswerCheck(LESSON_ANSWER_UP);
        else if (JOY_NEW(DPAD_LEFT))
            AnswerCheck(LESSON_ANSWER_LEFT);
        else if (JOY_NEW(DPAD_RIGHT))
            AnswerCheck(LESSON_ANSWER_RIGHT);
        else if (JOY_NEW(DPAD_DOWN))
            AnswerCheck(LESSON_ANSWER_DOWN);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        if (card->detailImage != LESSON_NO_IMAGE)
        {
            sViewer->view = VIEW_DETAIL;
            PlaySE(SE_CARD_FLIP);
            ShowImage(card->detailImage);
        }
        else
        {
            NextCard();
        }
    }
    else if (JOY_REPT(DPAD_RIGHT | DPAD_DOWN))
    {
        NextCard();
    }
    else if (JOY_REPT(DPAD_LEFT | DPAD_UP))
    {
        PrevCard();
    }
}

static void Task_LessonViewerInput(u8 taskId)
{
    switch (sViewer->view)
    {
    case VIEW_DECK:
        HandleDeckInput(taskId);
        break;
    case VIEW_DETAIL:
        if (JOY_NEW(A_BUTTON | B_BUTTON))
        {
            PlaySE(SE_CARD_FLIP);
            ShowCurrentCard();
        }
        break;
    case VIEW_RECAP:
        if (JOY_NEW(SELECT_BUTTON | A_BUTTON | B_BUTTON))
        {
            PlaySE(SE_DEX_PAGE);
            ShowCurrentCard();
        }
        break;
    case VIEW_RESULT_RIGHT:
        if (JOY_NEW(A_BUTTON | B_BUTTON))
            BeginExit(taskId);
        break;
    case VIEW_RESULT_WRONG:
        if (JOY_NEW(A_BUTTON | B_BUTTON))
        {
            PlaySE(SE_SELECT);
            ShowCurrentCard();
        }
        else if (JOY_NEW(L_BUTTON))
        {
            sViewer->view = VIEW_DECK;
            sViewer->card = 0;
            PlaySE(SE_DEX_PAGE);
            ShowCurrentCard();
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// Debug browser (make LESSON_DEBUG=1): boots into lesson 0, B moves to the next.
// ---------------------------------------------------------------------------

#ifdef LESSON_DEBUG
static EWRAM_DATA u16 sDebugLesson = 0;

static void CB2_LessonViewerDebugNext(void)
{
    sDebugLesson = (sDebugLesson + 1) % LESSON_COUNT;
    OpenLessonViewer(sDebugLesson, CB2_LessonViewerDebugNext);
}

void CB2_LessonViewerDebug(void)
{
    sDebugLesson = 0;
    OpenLessonViewer(sDebugLesson, CB2_LessonViewerDebugNext);
}
#endif

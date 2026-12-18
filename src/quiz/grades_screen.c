#include "global.h"
#include "gflib.h"
#include "scanline_effect.h"
#include "text_window_graphics.h"
#include "menu.h"
#include "task.h"
#include "overworld.h"
#include "text_window.h"
#include "strings.h"
#include "graphics.h"
#include "field_fadetransition.h"
#include "constants/songs.h"
#include "quiz/questions_201u_gen.h"
#include "quiz/quiz_stats.h"
#include "quiz/grades_screen.h"
#include "quiz/grades_map.h"

// GRADES screen (START menu).
//
//   Level 0: one row per category with the percent right.
//   Level 1: the topics of one category. Green percent = mastered (answers
//            on it are super effective), red = weak (not very effective).
//   The two lines at the bottom spell out the highlighted row.
//
//   Up/Down move, A opens a category, Left/Right flip between categories,
//   B goes back and leaves. SELECT (categories) opens the town map with each
//   place's percent and category (grades_map.c); B there comes back here.

#define ALL_CATEGORIES 0xFF

#define LIST_ROWS     6
#define ROW_HEIGHT    13
#define HEADER_Y      1
#define LIST_Y        18
#define DETAIL_Y      99
#define LIST_WIDTH    208
#define PERCENT_RIGHT 204  // percents are right-aligned to this x
#define NAME_X        12
#define NAME_MAX_X    160  // topic names are cut off here
#define FRAME_TILE    0x1AA

enum
{
    WIN_LIST,
    WIN_TOP_BAR
};

struct GradesScreen
{
    u8 state;
    u8 taskState;
    u8 level;      // 0 = categories, 1 = topics
    u8 category;   // category shown at level 1
    u8 cursor[2];  // highlighted row, per level
    u8 scroll[2];  // first row shown, per level
    u8 count;      // rows at this level
    bool8 toMap;   // leaving for the town map, not the field
    u8 items[QUIZ_STATS_MAX_TOPICS];  // category ids (level 0) or topic ids (level 1)
};

static EWRAM_DATA struct GradesScreen *sGrades = NULL;

static void CB2_LoadGrades(void);
static void CB2_Grades(void);
// The town map's B button comes back here; gMain.savedCallback still holds
// the field return.
void CB2_QuizGradesReturnFromMap(void)
{
    QuizGradesMap_Close();
    CB2_QuizGradesFromStartMenu();
}

static void VBlankCB_Grades(void);
static void Task_Grades(u8 taskId);
static void BuildItems(void);
static void DrawAll(void);

static const struct WindowTemplate sWinTemplates[] =
{
    [WIN_LIST] = {
        .bg = 0,
        .tilemapLeft = 2,
        .tilemapTop = 3,
        .width = 26,
        .height = 16,
        .paletteNum = 1,
        .baseBlock = 2
    },
    [WIN_TOP_BAR] = {
        .bg = 2,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 30,
        .height = 2,
        .paletteNum = 15,
        .baseBlock = 0x1C0
    },
    DUMMY_WIN_TEMPLATE
};

static const struct BgTemplate sBgTemplates[] =
{
    {
        .bg = 0,
        .charBaseIndex = 1,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0
    },
    {
        .bg = 2,
        .charBaseIndex = 1,
        .mapBaseIndex = 29,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 2,
        .baseTile = 0
    },
};

static const u8 sText_Title[]          = _("GRADES");
static const u8 sText_HintCategories[] = _("{DPAD_UPDOWN}PICK {A_BUTTON}TOPICS {SELECT_BUTTON}MAP {B_BUTTON}EXIT");
static const u8 sText_HintTopics[]     = _("{DPAD_UPDOWN}PICK {DPAD_LEFTRIGHT}CATEGORY {B_BUTTON}BACK");
static const u8 sText_AllTopics[]      = _("ALL TOPICS");
static const u8 sText_NoAnswers[]      = _("--");
static const u8 sText_Percent[]        = _("%");
static const u8 sText_MoreUp[]         = _("{UP_ARROW}");
static const u8 sText_MoreDown[]       = _("{DOWN_ARROW}");
static const u8 sText_RightOfTotal[]   = _("{STR_VAR_1} right out of the last {STR_VAR_2}.");
static const u8 sText_NothingYet[]     = _("No answers yet.");
static const u8 sText_TopicCounts[]    = _("Topics: {STR_VAR_1} mastered, {STR_VAR_2} weak.");
static const u8 sText_RatingNew[]      = _("NEW: 3 answers needed for a grade.");
static const u8 sText_RatingWeak[]     = _("WEAK: not very effective in battle.");
static const u8 sText_RatingOk[]       = _("STEADY: regular damage in battle.");
static const u8 sText_RatingMastered[] = _("MASTERED: super effective in battle!");

static const u8 *const sRatingTexts[] =
{
    [QUIZ_RATING_NEW]      = sText_RatingNew,
    [QUIZ_RATING_WEAK]     = sText_RatingWeak,
    [QUIZ_RATING_OK]       = sText_RatingOk,
    [QUIZ_RATING_MASTERED] = sText_RatingMastered,
};

// {background, text, shadow}
static const u8 sColorNormal[] = {TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_LIGHT_GRAY};
static const u8 sColorGreen[]  = {TEXT_COLOR_TRANSPARENT, TEXT_COLOR_GREEN, TEXT_COLOR_LIGHT_GREEN};
static const u8 sColorRed[]    = {TEXT_COLOR_TRANSPARENT, TEXT_COLOR_RED, TEXT_COLOR_LIGHT_RED};
static const u8 sColorTopBar[] = {TEXT_DYNAMIC_COLOR_6, TEXT_COLOR_WHITE, TEXT_COLOR_DARK_GRAY};

void CB2_QuizGradesFromStartMenu(void)
{
    if (gMain.savedCallback == NULL)
        gMain.savedCallback = CB2_ReturnToFieldWithOpenMenu;
    sGrades = AllocZeroed(sizeof(*sGrades));
    if (sGrades == NULL)
    {
        SetMainCallback2(gMain.savedCallback);
        return;
    }
    SetMainCallback2(CB2_LoadGrades);
}

static void VBlankCB_Grades(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void CB2_Grades(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void InitGradesBgs(void)
{
    DmaClearLarge16(3, (void *)VRAM, VRAM_SIZE, 0x1000);
    DmaClear32(3, (void *)OAM, OAM_SIZE);
    DmaClear16(3, (void *)PLTT, PLTT_SIZE);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_MODE_0);
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, sBgTemplates, NELEMS(sBgTemplates));
    ChangeBgX(0, 0, 0);
    ChangeBgY(0, 0, 0);
    ChangeBgX(2, 0, 0);
    ChangeBgY(2, 0, 0);
    InitWindows(sWinTemplates);
    DeactivateAllTextPrinters();
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON);
    ShowBg(0);
    ShowBg(2);
}

// The player's window frame around the list. It shares bg 0 with the list
// window, so it reaches the screen with that window's tilemap.
static void DrawFrame(void)
{
    FillBgTilemapBufferRect(0, FRAME_TILE + 0, 1, 2, 1, 1, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 1, 2, 2, 26, 1, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 2, 28, 2, 1, 1, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 3, 1, 3, 1, 16, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 5, 28, 3, 1, 16, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 6, 1, 19, 1, 1, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 7, 2, 19, 26, 1, 2);
    FillBgTilemapBufferRect(0, FRAME_TILE + 8, 28, 19, 1, 1, 2);
}

static void CB2_LoadGrades(void)
{
    switch (sGrades->state)
    {
    case 0:
        SetVBlankCallback(NULL);
        SetHBlankCallback(NULL);
        break;
    case 1:
        InitGradesBgs();
        break;
    case 2:
        ResetSpriteData();
        ResetPaletteFade();
        FreeAllSpritePalettes();
        ResetTasks();
        ScanlineEffect_Stop();
        break;
    case 3:
        LoadBgTiles(0, GetUserWindowGraphics(gSaveBlock2Ptr->optionsWindowFrameType)->tiles, 0x120, FRAME_TILE);
        LoadPalette(GetUserWindowGraphics(gSaveBlock2Ptr->optionsWindowFrameType)->palette, BG_PLTT_ID(2), PLTT_SIZE_4BPP);
        LoadPalette(gStandardMenuPalette, BG_PLTT_ID(1), PLTT_SIZE_4BPP);
        LoadPalette(GetTextWindowPalette(2), BG_PLTT_ID(15), PLTT_SIZE_4BPP);
        break;
    case 4:
        DrawFrame();
        break;
    case 5:
        sGrades->level = 0;
        BuildItems();
        DrawAll();
        break;
    default:
        CreateTask(Task_Grades, 0);
        SetMainCallback2(CB2_Grades);
        return;
    }
    sGrades->state++;
}

// Fills items[] for the current level
static void BuildItems(void)
{
    u8 i;

    sGrades->count = 0;
    if (sGrades->level == 0)
    {
        for (i = 0; i < QUIZ_CATEGORY_COUNT; i++)
            sGrades->items[sGrades->count++] = i;
    }
    else
    {
        for (i = 0; i < QUIZ_TOPIC_COUNT; i++)
        {
            if (gQuizTopicCategories[i] == sGrades->category)
                sGrades->items[sGrades->count++] = i;
        }
    }
}

// "85%" or "--" into dst
static void BufferPercent(u8 *dst, u16 right, u16 total)
{
    if (total == 0)
    {
        StringCopy(dst, sText_NoAnswers);
    }
    else
    {
        dst = ConvertIntToDecimalStringN(dst, QuizStats_Percent(right, total), STR_CONV_MODE_LEFT_ALIGN, 3);
        StringCopy(dst, sText_Percent);
    }
}

static void PrintPercent(u8 y, u16 right, u16 total, const u8 *color)
{
    BufferPercent(gStringVar1, right, total);
    AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, PERCENT_RIGHT - GetStringWidth(FONT_NORMAL, gStringVar1, 0), y,
                                 color, TEXT_SKIP_DRAW, gStringVar1);
}

static void PrintDetail(u16 right, u16 total, const u8 *secondLine)
{
    if (total == 0)
    {
        AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 4, DETAIL_Y, sColorNormal, TEXT_SKIP_DRAW, sText_NothingYet);
    }
    else
    {
        ConvertIntToDecimalStringN(gStringVar1, right, STR_CONV_MODE_LEFT_ALIGN, 4);
        ConvertIntToDecimalStringN(gStringVar2, total, STR_CONV_MODE_LEFT_ALIGN, 4);
        StringExpandPlaceholders(gStringVar4, sText_RightOfTotal);
        AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 4, DETAIL_Y, sColorNormal, TEXT_SKIP_DRAW, gStringVar4);
    }
    AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 4, DETAIL_Y + ROW_HEIGHT, sColorNormal, TEXT_SKIP_DRAW, secondLine);
}

static void DrawTopBar(void)
{
    const u8 *hint = (sGrades->level == 0) ? sText_HintCategories : sText_HintTopics;

    FillWindowPixelBuffer(WIN_TOP_BAR, PIXEL_FILL(15));
    AddTextPrinterParameterized3(WIN_TOP_BAR, FONT_SMALL, 8, 0, sColorTopBar, 0, sText_Title);
    AddTextPrinterParameterized3(WIN_TOP_BAR, FONT_SMALL, 0xE4 - GetStringWidth(FONT_SMALL, hint, 0), 0, sColorTopBar, 0, hint);
    PutWindowTilemap(WIN_TOP_BAR);
    CopyWindowToVram(WIN_TOP_BAR, COPYWIN_FULL);
}

static void DrawList(void)
{
    u8 level = sGrades->level;
    u8 cursor = sGrades->cursor[level];
    u8 scroll = sGrades->scroll[level];
    u16 right, total;
    u8 row, i;

    FillWindowPixelBuffer(WIN_LIST, PIXEL_FILL(1));

    // Header: what this page adds up to
    if (level == 0)
    {
        QuizStats_GetOverall(&right, &total);
        AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 4, HEADER_Y, sColorNormal, TEXT_SKIP_DRAW, sText_AllTopics);
    }
    else
    {
        QuizStats_GetCategory(sGrades->category, &right, &total);
        AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 4, HEADER_Y, sColorNormal, TEXT_SKIP_DRAW,
                                     gQuizCategoryNames[sGrades->category]);
    }
    PrintPercent(HEADER_Y, right, total, sColorNormal);
    FillWindowPixelRect(WIN_LIST, PIXEL_FILL(3), 0, LIST_Y - 3, LIST_WIDTH, 1);

    // Rows
    for (row = 0; row < LIST_ROWS && scroll + row < sGrades->count; row++)
    {
        u8 y = LIST_Y + row * ROW_HEIGHT;
        u8 item = sGrades->items[scroll + row];
        const u8 *color = sColorNormal;

        if (level == 0)
        {
            QuizStats_GetCategory(item, &right, &total);
            AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, NAME_X, y, sColorNormal, TEXT_SKIP_DRAW, gQuizCategoryNames[item]);
        }
        else
        {
            u8 rating = QuizStats_GetRating(item);

            QuizStats_GetTopic(item, &right, &total);
            AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, NAME_X, y, sColorNormal, TEXT_SKIP_DRAW, gQuizTopicNames[item]);
            if (rating == QUIZ_RATING_MASTERED)
                color = sColorGreen;
            else if (rating == QUIZ_RATING_WEAK)
                color = sColorRed;
        }
        // A long name must not run into the percent
        FillWindowPixelRect(WIN_LIST, PIXEL_FILL(1), NAME_MAX_X, y, LIST_WIDTH - NAME_MAX_X, ROW_HEIGHT);
        PrintPercent(y, right, total, color);
        if (scroll + row == cursor)
            AddTextPrinterParameterized3(WIN_LIST, FONT_NORMAL, 2, y, sColorNormal, TEXT_SKIP_DRAW, gText_SelectorArrow2);
    }

    // More rows above or below
    if (scroll > 0)
        AddTextPrinterParameterized3(WIN_LIST, FONT_SMALL, 150, HEADER_Y + 2, sColorNormal, TEXT_SKIP_DRAW, sText_MoreUp);
    if (scroll + LIST_ROWS < sGrades->count)
        AddTextPrinterParameterized3(WIN_LIST, FONT_SMALL, 160, HEADER_Y + 2, sColorNormal, TEXT_SKIP_DRAW, sText_MoreDown);

    // The highlighted row in words
    FillWindowPixelRect(WIN_LIST, PIXEL_FILL(3), 0, DETAIL_Y - 2, LIST_WIDTH, 1);
    if (sGrades->count != 0)
    {
        u8 item = sGrades->items[cursor];

        if (level == 0)
        {
            u8 mastered = 0, weak = 0;
            u8 counts[48];

            for (i = 0; i < QUIZ_TOPIC_COUNT; i++)
            {
                if (gQuizTopicCategories[i] == item)
                {
                    u8 rating = QuizStats_GetRating(i);

                    if (rating == QUIZ_RATING_MASTERED)
                        mastered++;
                    else if (rating == QUIZ_RATING_WEAK)
                        weak++;
                }
            }
            QuizStats_GetCategory(item, &right, &total);
            ConvertIntToDecimalStringN(gStringVar1, mastered, STR_CONV_MODE_LEFT_ALIGN, 2);
            ConvertIntToDecimalStringN(gStringVar2, weak, STR_CONV_MODE_LEFT_ALIGN, 2);
            StringExpandPlaceholders(counts, sText_TopicCounts);
            PrintDetail(right, total, counts);
        }
        else
        {
            QuizStats_GetTopic(item, &right, &total);
            PrintDetail(right, total, sRatingTexts[QuizStats_GetRating(item)]);
        }
    }

    PutWindowTilemap(WIN_LIST);
    CopyWindowToVram(WIN_LIST, COPYWIN_FULL);
}

static void DrawAll(void)
{
    DrawTopBar();
    DrawList();
}

static void MoveCursor(s8 delta)
{
    u8 level = sGrades->level;
    s16 cursor = sGrades->cursor[level] + delta;

    if (cursor < 0 || cursor >= sGrades->count)
        return;
    sGrades->cursor[level] = cursor;
    if (cursor < sGrades->scroll[level])
        sGrades->scroll[level] = cursor;
    else if (cursor >= sGrades->scroll[level] + LIST_ROWS)
        sGrades->scroll[level] = cursor - LIST_ROWS + 1;
    PlaySE(SE_SELECT);
    DrawList();
}

static void OpenCategory(u8 category)
{
    sGrades->level = 1;
    sGrades->category = category;
    sGrades->cursor[1] = 0;
    sGrades->scroll[1] = 0;
    BuildItems();
    DrawAll();
}

// TRUE when the player leaves the screen
static bool8 HandleInput(void)
{
    if (gMain.newAndRepeatedKeys & DPAD_UP)
    {
        MoveCursor(-1);
    }
    else if (gMain.newAndRepeatedKeys & DPAD_DOWN)
    {
        MoveCursor(1);
    }
    else if (sGrades->level == 0)
    {
        if (JOY_NEW(A_BUTTON))
        {
            PlaySE(SE_SELECT);
            OpenCategory(sGrades->items[sGrades->cursor[0]]);
        }
        else if (JOY_NEW(SELECT_BUTTON))
        {
            PlaySE(SE_SELECT);
            sGrades->toMap = TRUE;
            return TRUE;
        }
        else if (JOY_NEW(B_BUTTON | START_BUTTON))
        {
            PlaySE(SE_SELECT);
            return TRUE;
        }
    }
    else
    {
        if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
        {
            u8 category = sGrades->category;

            if (JOY_NEW(DPAD_LEFT))
                category = (category == 0) ? QUIZ_CATEGORY_COUNT - 1 : category - 1;
            else
                category = (category + 1) % QUIZ_CATEGORY_COUNT;
            PlaySE(SE_SELECT);
            sGrades->cursor[0] = category;
            OpenCategory(category);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            PlaySE(SE_SELECT);
            sGrades->level = 0;
            if (sGrades->cursor[0] < sGrades->scroll[0])
                sGrades->scroll[0] = sGrades->cursor[0];
            else if (sGrades->cursor[0] >= sGrades->scroll[0] + LIST_ROWS)
                sGrades->scroll[0] = sGrades->cursor[0] - LIST_ROWS + 1;
            BuildItems();
            DrawAll();
        }
        else if (JOY_NEW(START_BUTTON))
        {
            PlaySE(SE_SELECT);
            return TRUE;
        }
    }
    return FALSE;
}

static void Task_Grades(u8 taskId)
{
    switch (sGrades->taskState)
    {
    case 0:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
        SetVBlankCallback(VBlankCB_Grades);
        sGrades->taskState++;
        break;
    case 1:
        if (!gPaletteFade.active)
            sGrades->taskState++;
        break;
    case 2:
        if (HandleInput())
            sGrades->taskState++;
        break;
    case 3:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
        sGrades->taskState++;
        break;
    case 4:
        if (!gPaletteFade.active)
            sGrades->taskState++;
        break;
    default:
        FreeAllWindowBuffers();
        if (sGrades->toMap)
        {
            FREE_AND_SET_NULL(sGrades);
            DestroyTask(taskId);
            QuizGradesMap_Open(CB2_QuizGradesReturnFromMap);
            break;
        }
        gFieldCallback = FieldCB_DefaultWarpExit;
        SetMainCallback2(gMain.savedCallback);
        FREE_AND_SET_NULL(sGrades);
        DestroyTask(taskId);
        break;
    }
}

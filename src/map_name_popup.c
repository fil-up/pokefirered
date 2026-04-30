#include "global.h"
#include "gflib.h"
#include "task.h"
#include "event_data.h"
#include "text_window.h"
#include "quest_log.h"
#include "region_map.h"
#include "strings.h"
#include "quiz/route_completion.h"
#include "wild_encounter.h"
#include "constants/maps.h"

#define FLOOR_ROOFTOP 127

static void Task_MapNamePopup(u8 taskId);
static u16 MapNamePopupCreateWindow(bool32 palIntoFadedBuffer);
static void MapNamePopupPrintMapNameOnWindow(u16 windowId);
static u8 *MapNamePopupAppendFloorNum(u8 *dest, s8 flags);

#define tState              data[0]
#define tTimer              data[1]
#define tPos                data[2]
#define tReshow             data[3]
#define tWindowId           data[4]
#define tWindowExists       data[5]
#define tWindowCleared      data[6]
#define tWindowDestroyed    data[7]
#define tPalIntoFadedBuffer data[8]

void ShowMapNamePopup(bool32 palIntoFadedBuffer)
{
    u8 taskId;
    if (FlagGet(FLAG_DONT_SHOW_MAP_NAME_POPUP) != TRUE && !QL_IS_PLAYBACK_STATE)
    {
        taskId = FindTaskIdByFunc(Task_MapNamePopup);
        if (taskId == TASK_NONE)
        {
            taskId = CreateTask(Task_MapNamePopup, 90);
            ChangeBgX(0,  0x0000, 0);
            ChangeBgY(0, -0x1081, 0);
            gTasks[taskId].tState = 0;
            gTasks[taskId].tPos = 0;
            gTasks[taskId].tPalIntoFadedBuffer = palIntoFadedBuffer;
        }
        else
        {
            if (gTasks[taskId].tState != 4)
                gTasks[taskId].tState = 4;
            gTasks[taskId].tReshow = TRUE;
        }
    }
}

static void Task_MapNamePopup(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    switch (task->tState)
    {
    case 0:
        task->tWindowId = MapNamePopupCreateWindow(task->tPalIntoFadedBuffer);
        task->tWindowExists = TRUE;
        task->tState = 1;
        break;
    case 1:
        if (IsDma3ManagerBusyWithBgCopy())
            break;
        // fallthrough
    case 2:
        task->tPos -= 2;
        if (task->tPos <= -24)
        {
            task->tState = 3;
            task->tTimer = 0;
        }
        break;
    case 3:
        task->tTimer++;
        if (task->tTimer > 120)
        {
            task->tTimer = 0;
            task->tState = 4;
        }
        break;
    case 4:
        task->tPos += 2;
        if (task->tPos >= 0)
        {
            if (task->tReshow)
            {
                MapNamePopupPrintMapNameOnWindow(task->tWindowId);
                CopyWindowToVram(task->tWindowId, COPYWIN_GFX);
                task->tState = 1;
                task->tReshow = FALSE;
            }
            else
            {
                task->tState = 6;
                return;
            }
        }
    case 5:
        break;
    case 6:
        if (task->tWindowExists && !task->tWindowCleared)
        {
            rbox_fill_rectangle(task->tWindowId);
            CopyWindowToVram(task->tWindowId, COPYWIN_MAP);
            task->tWindowCleared = TRUE;
        }
        task->tState = 7;
        return;
    case 7:
        if (!IsDma3ManagerBusyWithBgCopy())
        {
            if (task->tWindowExists)
            {
                RemoveWindow(task->tWindowId);
                task->tWindowExists = FALSE;
                task->tWindowDestroyed = TRUE;
            }
            task->tState = 8;
            ChangeBgY(0, 0x00000000, 0);
        }
        return;
    case 8:
        DestroyTask(taskId);
        return;
    }
    SetGpuReg(REG_OFFSET_BG0VOFS, task->tPos);
}

void DismissMapNamePopup(void)
{
    u8 taskId;
    s16 *data;
    taskId = FindTaskIdByFunc(Task_MapNamePopup);
    if (taskId != TASK_NONE)
    {
        data = gTasks[taskId].data;
        if (tState < 6)
            tState = 6;
    }
}

bool32 IsMapNamePopupTaskActive(void)
{
    return FindTaskIdByFunc(Task_MapNamePopup) != TASK_NONE ? TRUE : FALSE;
}

#define WIN_PAL_NUM  13

static u16 MapNamePopupCreateWindow(bool32 palintoFadedBuffer)
{
    struct WindowTemplate windowTemplate = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 29,
        .width = 14,
        .height = 2,
        .paletteNum = WIN_PAL_NUM,
        .baseBlock = 0x001
    };
    u16 windowId;
    u16 tileNum = 0x01D;
    if (gMapHeader.floorNum != 0)
    {
        if (gMapHeader.floorNum != FLOOR_ROOFTOP)
        {
            windowTemplate.width += 5;
            tileNum = 0x027;
        }
        else
        {
            // ROOFTOP
            windowTemplate.width += 8;
            tileNum = 0x02D;
        }
    }
    windowId = AddWindow(&windowTemplate);
    if (palintoFadedBuffer)
        LoadPalette(GetTextWindowPalette(3), BG_PLTT_ID(WIN_PAL_NUM), PLTT_SIZE_4BPP);
    else
        CpuCopy16(GetTextWindowPalette(3), &gPlttBufferUnfaded[BG_PLTT_ID(WIN_PAL_NUM)], PLTT_SIZE_4BPP);
    LoadStdWindowTiles(windowId, tileNum);
    DrawTextBorderOuter(windowId, tileNum, WIN_PAL_NUM);
    PutWindowTilemap(windowId);
    MapNamePopupPrintMapNameOnWindow(windowId);
    CopyWindowToVram(windowId, COPYWIN_FULL);
    return windowId;
}

static void MapNamePopupPrintMapNameOnWindow(u16 windowId)
{
    u8 mapName[25];
    u32 maxWidth = 112;
    u32 xpos;
    u8 *ptr = GetMapName(mapName, gMapHeader.regionMapSectionId, 0);
    if (gMapHeader.floorNum != 0)
    {
        ptr = MapNamePopupAppendFloorNum(ptr, gMapHeader.floorNum);
        maxWidth = gMapHeader.floorNum != FLOOR_ROOFTOP ? 152 : 176;
    }
    xpos = (maxWidth - GetStringWidth(FONT_NORMAL, mapName, -1)) / 2;
    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    AddTextPrinterParameterized(windowId, FONT_NORMAL, mapName, xpos, 2, TEXT_SKIP_DRAW, NULL);
}

static u8 *MapNamePopupAppendFloorNum(u8 *dest, s8 floorNum)
{
    if (floorNum == 0)
        return dest;
    *dest++ = CHAR_SPACE;
    if (floorNum == FLOOR_ROOFTOP)
        return StringCopy(dest, gText_Rooftop2);
    if (floorNum < 0)
    {
        *dest++ = CHAR_B;
        floorNum *= -1;
    }
    dest = ConvertIntToDecimalStringN(dest, floorNum, STR_CONV_MODE_LEFT_ALIGN, 2);
    *dest++ = CHAR_F;
    *dest = EOS;
    return dest;
}

#undef tPalIntoFadedBuffer
#undef tWindowDestroyed
#undef tWindowCleared
#undef tWindowExists
#undef tWindowId
#undef tReshow
#undef tPos
#undef tTimer
#undef tState

// ============================================
// Route Completion Status Banner
// ============================================

static void Task_RouteCompletionStatus(u8 taskId);
static u16 RouteCompletionStatusCreateWindow(void);
static void RouteCompletionStatusPrintContent(u16 windowId, u16 headerId);

// Task data defines for status banner
#define tStatusState              data[0]
#define tStatusTimer              data[1]
#define tStatusPos                data[2]
#define tStatusWindowId           data[4]
#define tStatusWindowExists       data[5]
#define tStatusWindowCleared      data[6]
#define tStatusHeaderId           data[9]

// Terrain label strings
static const u8 sText_Grass[] = _("Grass-");
static const u8 sText_Surf[] = _(" Surf-");
static const u8 sText_OldRod[] = _(" Old-");
static const u8 sText_GoodRod[] = _(" Good-");
static const u8 sText_SuperRod[] = _(" Super-");
static const u8 sText_Slash[] = _("/");

// Helper: Get wild mon header ID for current map
static u16 GetWildMonHeaderIdForCurrentMap(void)
{
    u16 i;
    
    for (i = 0; ; i++)
    {
        const struct WildPokemonHeader *wildHeader = &gWildMonHeaders[i];
        if (wildHeader->mapGroup == MAP_GROUP(MAP_UNDEFINED))
            return 0xFFFF;  // No header found
        
        if (gWildMonHeaders[i].mapGroup == gSaveBlock1Ptr->location.mapGroup &&
            gWildMonHeaders[i].mapNum == gSaveBlock1Ptr->location.mapNum)
        {
            return i;
        }
    }
}

// Check if map has any encounter tables
static bool8 MapHasEncounterTables(u16 headerId)
{
    if (headerId == 0xFFFF)
        return FALSE;
    
    return (gWildMonHeaders[headerId].landMonsInfo != NULL ||
            gWildMonHeaders[headerId].waterMonsInfo != NULL ||
            gWildMonHeaders[headerId].fishingMonsInfo != NULL);
}

void ShowRouteCompletionStatusBanner(void)
{
    u8 taskId;
    u16 headerId;
    
    // Don't show if quest log playback
    if (QL_IS_PLAYBACK_STATE)
        return;
    
    // Get current map's wild header
    headerId = GetWildMonHeaderIdForCurrentMap();
    
    // Only show if map has encounter tables
    if (!MapHasEncounterTables(headerId))
        return;
    
    // Check if task already exists
    taskId = FindTaskIdByFunc(Task_RouteCompletionStatus);
    if (taskId == TASK_NONE)
    {
        taskId = CreateTask(Task_RouteCompletionStatus, 89);  // Higher priority than map name
        gTasks[taskId].tStatusState = 0;
        gTasks[taskId].tStatusPos = 0;
        gTasks[taskId].tStatusHeaderId = headerId;
    }
}

static void Task_RouteCompletionStatus(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    
    switch (task->tStatusState)
    {
    case 0:
        task->tStatusWindowId = RouteCompletionStatusCreateWindow();
        RouteCompletionStatusPrintContent(task->tStatusWindowId, task->tStatusHeaderId);
        CopyWindowToVram(task->tStatusWindowId, COPYWIN_FULL);
        task->tStatusWindowExists = TRUE;
        task->tStatusState = 1;
        break;
    case 1:
        if (IsDma3ManagerBusyWithBgCopy())
            break;
        // fallthrough
    case 2:
        task->tStatusPos += 2;
        if (task->tStatusPos >= 24)
        {
            task->tStatusState = 3;
            task->tStatusTimer = 0;
        }
        break;
    case 3:
        task->tStatusTimer++;
        if (task->tStatusTimer > 120)
        {
            task->tStatusTimer = 0;
            task->tStatusState = 4;
        }
        break;
    case 4:
        task->tStatusPos -= 2;
        if (task->tStatusPos <= 0)
        {
            task->tStatusState = 5;
        }
        break;
    case 5:
        if (task->tStatusWindowExists && !task->tStatusWindowCleared)
        {
            rbox_fill_rectangle(task->tStatusWindowId);
            CopyWindowToVram(task->tStatusWindowId, COPYWIN_MAP);
            task->tStatusWindowCleared = TRUE;
        }
        task->tStatusState = 6;
        break;
    case 6:
        if (!IsDma3ManagerBusyWithBgCopy())
        {
            if (task->tStatusWindowExists)
            {
                RemoveWindow(task->tStatusWindowId);
                task->tStatusWindowExists = FALSE;
            }
            task->tStatusState = 7;
        }
        break;
    case 7:
        DestroyTask(taskId);
        return;
    }
    
    // Update BG1 vertical offset for slide animation (opposite direction from map name)
    // Map name slides up from bottom, status banner slides down from top
    if (task->tStatusState >= 1 && task->tStatusState <= 4)
    {
        SetGpuReg(REG_OFFSET_BG1VOFS, -task->tStatusPos);
    }
}

#define STATUS_WIN_PAL_NUM  14

static u16 RouteCompletionStatusCreateWindow(void)
{
    struct WindowTemplate windowTemplate = {
        .bg = 1,  // Use BG1 instead of BG0 to avoid conflict with map name
        .tilemapLeft = 1,
        .tilemapTop = 0,  // Top of screen (will slide in)
        .width = 28,
        .height = 2,
        .paletteNum = STATUS_WIN_PAL_NUM,
        .baseBlock = 0x030  // After map name popup tiles
    };
    u16 windowId;
    u16 tileNum = 0x06A;  // After map name popup border tiles
    
    windowId = AddWindow(&windowTemplate);
    CpuCopy16(GetTextWindowPalette(3), &gPlttBufferUnfaded[BG_PLTT_ID(STATUS_WIN_PAL_NUM)], PLTT_SIZE_4BPP);
    LoadStdWindowTiles(windowId, tileNum);
    DrawTextBorderOuter(windowId, tileNum, STATUS_WIN_PAL_NUM);
    PutWindowTilemap(windowId);
    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    
    return windowId;
}

static void RouteCompletionStatusPrintContent(u16 windowId, u16 headerId)
{
    u8 buffer[128];
    u8 *ptr = buffer;
    u8 cleared, total;
    bool8 hasContent = FALSE;
    
    // Check each terrain type and add to buffer if present
    GetTerrainProgress(headerId, TERRAIN_TYPE_LAND, &cleared, &total);
    if (total > 0)
    {
        ptr = StringCopy(ptr, sText_Grass);
        ptr = ConvertIntToDecimalStringN(ptr, cleared, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Slash);
        ptr = ConvertIntToDecimalStringN(ptr, total, STR_CONV_MODE_LEFT_ALIGN, 2);
        hasContent = TRUE;
    }
    
    GetTerrainProgress(headerId, TERRAIN_TYPE_WATER, &cleared, &total);
    if (total > 0)
    {
        ptr = StringCopy(ptr, sText_Surf);
        ptr = ConvertIntToDecimalStringN(ptr, cleared, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Slash);
        ptr = ConvertIntToDecimalStringN(ptr, total, STR_CONV_MODE_LEFT_ALIGN, 2);
        hasContent = TRUE;
    }
    
    GetTerrainProgress(headerId, TERRAIN_TYPE_OLD_ROD, &cleared, &total);
    if (total > 0)
    {
        ptr = StringCopy(ptr, sText_OldRod);
        ptr = ConvertIntToDecimalStringN(ptr, cleared, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Slash);
        ptr = ConvertIntToDecimalStringN(ptr, total, STR_CONV_MODE_LEFT_ALIGN, 2);
        hasContent = TRUE;
    }
    
    GetTerrainProgress(headerId, TERRAIN_TYPE_GOOD_ROD, &cleared, &total);
    if (total > 0)
    {
        ptr = StringCopy(ptr, sText_GoodRod);
        ptr = ConvertIntToDecimalStringN(ptr, cleared, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Slash);
        ptr = ConvertIntToDecimalStringN(ptr, total, STR_CONV_MODE_LEFT_ALIGN, 2);
        hasContent = TRUE;
    }
    
    GetTerrainProgress(headerId, TERRAIN_TYPE_SUPER_ROD, &cleared, &total);
    if (total > 0)
    {
        ptr = StringCopy(ptr, sText_SuperRod);
        ptr = ConvertIntToDecimalStringN(ptr, cleared, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Slash);
        ptr = ConvertIntToDecimalStringN(ptr, total, STR_CONV_MODE_LEFT_ALIGN, 2);
        hasContent = TRUE;
    }
    
    *ptr = EOS;
    
    if (hasContent)
    {
        // Center the text in the window
        u32 textWidth = GetStringWidth(FONT_SMALL, buffer, -1);
        u32 windowWidth = 28 * 8;  // 28 tiles * 8 pixels
        u32 xpos = (windowWidth > textWidth) ? (windowWidth - textWidth) / 2 : 0;
        AddTextPrinterParameterized(windowId, FONT_SMALL, buffer, xpos, 3, TEXT_SKIP_DRAW, NULL);
    }
}

#undef tStatusHeaderId
#undef tStatusWindowCleared
#undef tStatusWindowExists
#undef tStatusWindowId
#undef tStatusPos
#undef tStatusTimer
#undef tStatusState
#undef STATUS_WIN_PAL_NUM

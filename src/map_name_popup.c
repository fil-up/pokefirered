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
static u16 MapNamePopupCreateWindow(bool32 palIntoFadedBuffer, bool8 hasCompletionStatus, u16 headerId);
static void MapNamePopupPrintMapNameOnWindow(u16 windowId, bool8 hasCompletionStatus);
static void MapNamePopupPrintCompletionStatus(u16 windowId, u16 headerId);
static u8 *MapNamePopupAppendFloorNum(u8 *dest, s8 flags);
static u16 GetWildMonHeaderIdForCurrentMap(void);
static bool8 MapHasEncounterTables(u16 headerId);

#define tState              data[0]
#define tTimer              data[1]
#define tPos                data[2]
#define tReshow             data[3]
#define tWindowId           data[4]
#define tWindowExists       data[5]
#define tWindowCleared      data[6]
#define tWindowDestroyed    data[7]
#define tPalIntoFadedBuffer data[8]
#define tHeaderId           data[9]
#define tHasCompletion      data[10]

void ShowMapNamePopup(bool32 palIntoFadedBuffer)
{
    u8 taskId;
    u16 headerId;
    bool8 hasCompletion;
    
    if (FlagGet(FLAG_DONT_SHOW_MAP_NAME_POPUP) != TRUE && !QL_IS_PLAYBACK_STATE)
    {
        // Check if this map has encounter data for completion status
        headerId = GetWildMonHeaderIdForCurrentMap();
        hasCompletion = MapHasEncounterTables(headerId);
        
        taskId = FindTaskIdByFunc(Task_MapNamePopup);
        if (taskId == TASK_NONE)
        {
            taskId = CreateTask(Task_MapNamePopup, 90);
            ChangeBgX(0,  0x0000, 0);
            ChangeBgY(0, -0x1081, 0);
            gTasks[taskId].tState = 0;
            gTasks[taskId].tPos = 0;
            gTasks[taskId].tPalIntoFadedBuffer = palIntoFadedBuffer;
            gTasks[taskId].tHeaderId = headerId;
            gTasks[taskId].tHasCompletion = hasCompletion;
        }
        else
        {
            if (gTasks[taskId].tState != 4)
                gTasks[taskId].tState = 4;
            gTasks[taskId].tReshow = TRUE;
            gTasks[taskId].tHeaderId = headerId;
            gTasks[taskId].tHasCompletion = hasCompletion;
        }
    }
}

static void Task_MapNamePopup(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    switch (task->tState)
    {
    case 0:
        task->tWindowId = MapNamePopupCreateWindow(task->tPalIntoFadedBuffer, task->tHasCompletion, task->tHeaderId);
        task->tWindowExists = TRUE;
        task->tState = 1;
        break;
    case 1:
        if (IsDma3ManagerBusyWithBgCopy())
            break;
        // fallthrough
    case 2:
        {
            // Slide distance depends on window height
            // Standard window: 2 tiles (16px) needs -24 slide
            // Completion window: 4 tiles (32px) needs -40 slide
            s16 slideTarget = task->tHasCompletion ? -40 : -24;
            task->tPos -= 2;
            if (task->tPos <= slideTarget)
            {
                task->tState = 3;
                task->tTimer = 0;
            }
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
                MapNamePopupPrintMapNameOnWindow(task->tWindowId, task->tHasCompletion);
                if (task->tHasCompletion)
                    MapNamePopupPrintCompletionStatus(task->tWindowId, task->tHeaderId);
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

static u16 MapNamePopupCreateWindow(bool32 palintoFadedBuffer, bool8 hasCompletionStatus, u16 headerId)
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
    
    // Expand window for completion status (second line)
    if (hasCompletionStatus)
    {
        windowTemplate.width = 28;  // Wider to fit completion info
        windowTemplate.height = 4;  // Taller to fit second line
        windowTemplate.tilemapTop = 28;  // Position for taller window (shifted down from 27)
        tileNum = 0x070;  // Use later tile offset
    }
    else if (gMapHeader.floorNum != 0)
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
    
    // Print map name (first line)
    MapNamePopupPrintMapNameOnWindow(windowId, hasCompletionStatus);
    
    // Print completion status (second line) if applicable
    if (hasCompletionStatus)
        MapNamePopupPrintCompletionStatus(windowId, headerId);
    
    // Copy everything to VRAM at once
    CopyWindowToVram(windowId, COPYWIN_FULL);
    return windowId;
}

static void MapNamePopupPrintMapNameOnWindow(u16 windowId, bool8 hasCompletionStatus)
{
    u8 mapName[25];
    u32 maxWidth;
    u32 xpos;
    u8 *ptr = GetMapName(mapName, gMapHeader.regionMapSectionId, 0);
    
    // Append floor number if applicable (regardless of completion status)
    if (gMapHeader.floorNum != 0)
        ptr = MapNamePopupAppendFloorNum(ptr, gMapHeader.floorNum);
    
    // Determine max width based on window type
    if (hasCompletionStatus)
    {
        // Wide window for completion status (28 tiles * 8 pixels)
        maxWidth = 224;
    }
    else if (gMapHeader.floorNum != 0)
    {
        maxWidth = gMapHeader.floorNum != FLOOR_ROOFTOP ? 152 : 176;
    }
    else
    {
        // Standard width (14 tiles * 8 pixels)
        maxWidth = 112;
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

#undef tHasCompletion
#undef tHeaderId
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
// Completion Status Helpers (integrated into map name popup)
// ============================================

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

// Print completion status on second line of map name popup
static void MapNamePopupPrintCompletionStatus(u16 windowId, u16 headerId)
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
        // Center the text in the window (28 tiles * 8 pixels = 224 pixels)
        u32 textWidth = GetStringWidth(FONT_SMALL, buffer, -1);
        u32 windowWidth = 28 * 8;
        u32 xpos = (windowWidth > textWidth) ? (windowWidth - textWidth) / 2 : 0;
        // Print on second line (y = 16 for second row in 4-tile-high window)
        AddTextPrinterParameterized(windowId, FONT_SMALL, buffer, xpos, 16, TEXT_SKIP_DRAW, NULL);
    }
}

// ============================================
// Legacy Route Completion Status Banner (DISABLED - now integrated into map popup)
// ============================================

void ShowRouteCompletionStatusBanner(void)
{
    // DISABLED: Completion status is now shown as second line in map name popup
    // This function is kept for API compatibility but does nothing
    return;
}

// Dead code removed - Task_RouteCompletionStatus, RouteCompletionStatusCreateWindow, 
// and RouteCompletionStatusPrintContent are no longer needed since completion status
// is now displayed as the second line in the map name popup.

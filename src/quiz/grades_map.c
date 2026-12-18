#include "global.h"
#include "string_util.h"
#include "region_map.h"
#include "event_data.h"
#include "constants/flags.h"
#include "constants/region_map_sections.h"
#include "quiz/quiz_stats.h"
#include "quiz/grades_map.h"
#include "grades_map_gen.h"

static EWRAM_DATA bool8 sGradesMapActive = FALSE;

static const u8 sText_NoAnswers[] = _("--");
static const u8 sText_Percent[]   = _("%");

void QuizGradesMap_Open(MainCallback returnCallback)
{
    sGradesMapActive = TRUE;
    InitRegionMapWithExitCB(REGIONMAP_TYPE_NORMAL, returnCallback);
}

void QuizGradesMap_Close(void)
{
    sGradesMapActive = FALSE;
}

bool8 QuizGradesMap_IsActive(void)
{
    return sGradesMapActive;
}

u8 QuizGradesMap_GetCategory(u16 mapsec)
{
    if (mapsec < KANTO_MAPSEC_START || mapsec >= MAPSEC_NONE)
        return QUIZ_GRADES_MAPSEC_NONE;
    if (mapsec == MAPSEC_ROUTE_22 && FlagGet(FLAG_BADGE07_GET))
        return QUIZ_GRADES_ROUTE22_LATE_CATEGORY;
    return sQuizMapsecCategory[mapsec - KANTO_MAPSEC_START];
}

void QuizGradesMap_BufferPercent(u8 *dst, u8 category)
{
    u16 right, total;

    QuizStats_GetCategory(category, &right, &total);
    if (total == 0)
    {
        StringCopy(dst, sText_NoAnswers);
        return;
    }
    dst = ConvertIntToDecimalStringN(dst, QuizStats_Percent(right, total), STR_CONV_MODE_LEFT_ALIGN, 3);
    StringCopy(dst, sText_Percent);
}

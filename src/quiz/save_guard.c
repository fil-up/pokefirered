#include "global.h"
#include "overworld.h"
#include "quest_log.h"
#include "quiz/questions_201u_gen.h"
#include "quiz/save_guard.h"

extern const struct MapHeader *const *gMapGroups[];

// ---------------------------------------------------------------------------
// The save layout contract (see SAVE_COMPAT.md).
//
// A player's save must load in every later build, so the place of every field
// below is frozen. If one of these fails, a change moved saved data: put the
// new field AFTER quizStamp (or in a hole listed in SAVE_COMPAT.md) instead,
// or write a migration. Do not "fix" the number here. (The offset comments in
// struct SaveBlock1 are the original game's and are stale past quizDataV2;
// the numbers below are the real ones.)
// ---------------------------------------------------------------------------
STATIC_ASSERT(offsetof(struct SaveBlock1, flags) == 0x0EE0, SaveLayout_Flags);
STATIC_ASSERT(offsetof(struct SaveBlock1, vars) == 0x1000, SaveLayout_Vars);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizDataV2) == 0x348C, SaveLayout_QuizDataV2);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizDataV2.emuSpeed) == 0x348D, SaveLayout_EmuSpeed);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizDataV2.speciesCleared) == 0x348E, SaveLayout_SpeciesCleared);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizDataV2.masteryCount) == 0x34A2, SaveLayout_MasteryCount);
STATIC_ASSERT(offsetof(struct SaveBlock1, ramScript) == 0x354C, SaveLayout_RamScript);
STATIC_ASSERT(offsetof(struct SaveBlock1, trainerTower) == 0x3CA8, SaveLayout_TrainerTower);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizStats) == 0x3CD8, SaveLayout_QuizStats);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizStats.right) == 0x3CDA, SaveLayout_QuizStatsRight);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizStats.total) == 0x3D3A, SaveLayout_QuizStatsTotal);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizJohto) == 0x3D9C, SaveLayout_QuizJohto);
STATIC_ASSERT(offsetof(struct SaveBlock1, quizStamp) == 0x3DD0, SaveLayout_QuizStamp);
STATIC_ASSERT(sizeof(struct SaveBlock1) == 0x3DD4, SaveLayout_Size);
STATIC_ASSERT(QUIZ_STATS_MAX_TOPICS == 96, SaveLayout_TopicSlots);
STATIC_ASSERT(QUIZ_MAX_SPECIES == 152, SaveLayout_MasterySpecies);
STATIC_ASSERT(QUIZ_CLEARED_BYTES == 20, SaveLayout_ClearedBytes);
STATIC_ASSERT(QUIZ_TOPICS_VERSION == 100, SaveLayout_TopicsVersionWouldWipeGrades);

static u16 HashBytes(u16 hash, const void *data, u32 size)
{
    const u8 *bytes = data;
    u32 i;

    // hash * 33 + byte: cheap on the GBA and order-sensitive.
    for (i = 0; i < size; i++)
        hash = (hash << 5) + hash + bytes[i];
    return hash;
}

// Where the player can stand and who stands there: the map's size, every
// tile, and the place of every person, door, trigger and sign. Scripts and
// text are left out, since editing those cannot strand a saved player.
static u16 HashMap(const struct MapHeader *header)
{
    const struct MapLayout *layout = header->mapLayout;
    const struct MapEvents *events = header->events;
    u16 hash = 5381;
    u32 i;

    if (layout != NULL)
    {
        hash = HashBytes(hash, &layout->width, sizeof(layout->width));
        hash = HashBytes(hash, &layout->height, sizeof(layout->height));
        hash = HashBytes(hash, layout->map, layout->width * layout->height * sizeof(u16));
    }
    if (events != NULL)
    {
        hash = HashBytes(hash, events, 4);  // the four counts
        for (i = 0; i < events->objectEventCount; i++)
        {
            // everything but the script pointer, which moves with every build
            hash = HashBytes(hash, &events->objectEvents[i], offsetof(struct ObjectEventTemplate, script));
            hash = HashBytes(hash, &events->objectEvents[i].flagId, sizeof(u16));
        }
        hash = HashBytes(hash, events->warps, events->warpCount * sizeof(struct WarpEvent));
        for (i = 0; i < events->coordEventCount; i++)
            hash = HashBytes(hash, &events->coordEvents[i], offsetof(struct CoordEvent, script));
        for (i = 0; i < events->bgEventCount; i++)
            hash = HashBytes(hash, &events->bgEvents[i], offsetof(struct BgEvent, bgUnion));
    }
    if (hash == 0)
        hash = 1;  // 0 means "no stamp"
    return hash;
}

static u16 SavedMapHash(void)
{
    return HashMap(Overworld_GetMapHeaderByGroupAndId(gSaveBlock1Ptr->location.mapGroup,
                                                      gSaveBlock1Ptr->location.mapNum));
}

// A fingerprint of this build: where a few things landed in the ROM. Nearly
// every change to code or data moves at least one of them. It only has to
// tell "same build" from "another build" most of the time; a miss costs one
// stale quest log replay, nothing more.
static u16 BuildTag(void)
{
    u32 parts[5];
    u16 tag;

    parts[0] = (u32)gMapGroups[0][0];
    parts[1] = (u32)gQuizTopicNames[QUIZ_TOPIC_COUNT - 1];
    parts[2] = (u32)gQuiz201UPools;
    parts[3] = (u32)SaveGuard_StampSave;
    parts[4] = (u32)gMapGroups;
    tag = HashBytes(5381, parts, sizeof(parts));
    if (tag == 0)
        tag = 1;
    return tag;
}

void SaveGuard_StampSave(void)
{
    gSaveBlock1Ptr->quizStamp.buildTag = BuildTag();
    gSaveBlock1Ptr->quizStamp.mapHash = SavedMapHash();
}

void SaveGuard_OnContinue(void)
{
    u16 tag = gSaveBlock1Ptr->quizStamp.buildTag;

    if (tag != 0 && tag != BuildTag())
        ResetQuestLog();
}

bool8 SaveGuard_SavedMapChanged(void)
{
    u16 hash = gSaveBlock1Ptr->quizStamp.mapHash;

    return hash != 0 && hash != SavedMapHash();
}

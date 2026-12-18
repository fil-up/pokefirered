#include "global.h"
#include "quiz/questions_201u_gen.h"
#include "quiz/quiz_stats.h"

STATIC_ASSERT(QUIZ_TOPIC_COUNT <= QUIZ_STATS_MAX_TOPICS, QuizStatsTooManyTopics);

// The saved record. It is keyed by topic id, and topic ids change whenever
// the question bank's topic list does, so a record made for another topic
// list is thrown away (QUIZ_TOPICS_VERSION is a fingerprint of that list).
// A new game and a save from before this feature both start as all zeros.
static struct QuizStatsSave *GetStats(void)
{
    struct QuizStatsSave *stats = &gSaveBlock1Ptr->quizStats;

    if (stats->version != QUIZ_TOPICS_VERSION)
    {
        memset(stats, 0, sizeof(*stats));
        stats->version = QUIZ_TOPICS_VERSION;
    }
    return stats;
}

void QuizStats_Record(u8 topicId, bool8 correct)
{
    struct QuizStatsSave *stats;
    u8 right, total;

    if (topicId >= QUIZ_TOPIC_COUNT)
        return;
    stats = GetStats();
    right = stats->right[topicId];
    total = stats->total[topicId];

    // Recent answers count for more: once the window is full, a quarter of
    // the old record is dropped before the new answer goes in.
    if (total >= QUIZ_STATS_WINDOW)
    {
        right = (right * 3 + 2) / 4;
        total = total * 3 / 4;
        if (right > total)
            right = total;
    }
    total++;
    if (correct)
        right++;

    stats->right[topicId] = right;
    stats->total[topicId] = total;
}

void QuizStats_GetTopic(u8 topicId, u16 *right, u16 *total)
{
    *right = 0;
    *total = 0;
    if (topicId < QUIZ_TOPIC_COUNT)
    {
        const struct QuizStatsSave *stats = GetStats();

        *right = stats->right[topicId];
        *total = stats->total[topicId];
    }
}

void QuizStats_GetCategory(u8 categoryId, u16 *right, u16 *total)
{
    const struct QuizStatsSave *stats = GetStats();
    u8 i;

    *right = 0;
    *total = 0;
    for (i = 0; i < QUIZ_TOPIC_COUNT; i++)
    {
        if (gQuizTopicCategories[i] == categoryId)
        {
            *right += stats->right[i];
            *total += stats->total[i];
        }
    }
}

void QuizStats_GetOverall(u16 *right, u16 *total)
{
    const struct QuizStatsSave *stats = GetStats();
    u8 i;

    *right = 0;
    *total = 0;
    for (i = 0; i < QUIZ_TOPIC_COUNT; i++)
    {
        *right += stats->right[i];
        *total += stats->total[i];
    }
}

u8 QuizStats_Percent(u16 right, u16 total)
{
    if (total == 0)
        return 0;
    return (u32)right * 100 / total;
}

u8 QuizStats_GetRating(u8 topicId)
{
    u16 right, total;
    u8 percent;

    QuizStats_GetTopic(topicId, &right, &total);
    if (total < QUIZ_STATS_WEAK_MIN_ANSWERS)
        return QUIZ_RATING_NEW;

    percent = QuizStats_Percent(right, total);
    if (percent >= QUIZ_STATS_MASTERED_PERCENT)
        return (total >= QUIZ_STATS_MASTERED_MIN_ANSWERS) ? QUIZ_RATING_MASTERED : QUIZ_RATING_OK;
    if (percent < QUIZ_STATS_WEAK_PERCENT)
        return QUIZ_RATING_WEAK;
    return QUIZ_RATING_OK;
}

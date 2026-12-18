#ifndef GUARD_QUIZ_STATS_H
#define GUARD_QUIZ_STATS_H

#include "global.h"

// Per-topic record of the player's answers (Phase 16, Step 3c).
//
// Every answer in every battle is counted against the question's topic. The
// record drives how hard a right answer hits in trainer battles and is what
// the GRADES screen (START menu) shows.

// The record is a rolling one: once a topic has this many answers on file,
// the counts are scaled down by a quarter before the next one is added, so
// the percentage follows roughly the last 20 answers.
#define QUIZ_STATS_WINDOW               20

// MASTERED (super effective): at least this percentage right...
#define QUIZ_STATS_MASTERED_PERCENT     80
// ...over at least this many answers on file.
#define QUIZ_STATS_MASTERED_MIN_ANSWERS 5
// WEAK (not very effective): under this percentage right...
#define QUIZ_STATS_WEAK_PERCENT         50
// ...over at least this many answers on file.
#define QUIZ_STATS_WEAK_MIN_ANSWERS     3

enum QuizTopicRating
{
    QUIZ_RATING_NEW,       // not enough answers yet: normal damage
    QUIZ_RATING_WEAK,      // not very effective
    QUIZ_RATING_OK,        // normal damage
    QUIZ_RATING_MASTERED,  // super effective
};

void QuizStats_Record(u8 topicId, bool8 correct);
void QuizStats_GetTopic(u8 topicId, u16 *right, u16 *total);
void QuizStats_GetCategory(u8 categoryId, u16 *right, u16 *total);
void QuizStats_GetOverall(u16 *right, u16 *total);
u8 QuizStats_GetRating(u8 topicId);
u8 QuizStats_Percent(u16 right, u16 total);

#endif // GUARD_QUIZ_STATS_H

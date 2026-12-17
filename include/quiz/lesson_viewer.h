#ifndef GUARD_QUIZ_LESSON_VIEWER_H
#define GUARD_QUIZ_LESSON_VIEWER_H

#include "global.h"
#include "constants/lessons.h"

// Full-screen, image-first lesson viewer.
//
// A lesson is a deck of pre-rendered 240x160 cards built by
// tools/quiz/lessons/build_lessons.py. Cards are grouped by "ladder level"
// (the SOA command verbs): LIST -> DESCRIBE -> COMPARE -> CALC -> TRAP -> QUIZ.
//
// Controls:
//   D-pad Right/Down  next card          L / R   jump to previous / next level
//   D-pad Left/Up     previous card      A       open the card's detail (or next card)
//   SELECT            recap card         B       back / exit
// On the final check question the D-pad picks an answer instead.
//
// From scripts:  showlesson LESSON_xxx   (VAR_RESULT = TRUE if the check was passed)

#define LESSON_LEVEL_LIST     0
#define LESSON_LEVEL_DESCRIBE 1
#define LESSON_LEVEL_COMPARE  2
#define LESSON_LEVEL_CALC     3
#define LESSON_LEVEL_TRAP     4
#define LESSON_LEVEL_QUIZ     5

#define LESSON_CARD_NORMAL 0
#define LESSON_CARD_CHECK  1

#define LESSON_ANSWER_UP    0
#define LESSON_ANSWER_LEFT  1
#define LESSON_ANSWER_RIGHT 2
#define LESSON_ANSWER_DOWN  3

#define LESSON_NO_IMAGE 0xFF

struct LessonImage
{
    const u32 *tiles;   // LZ77, 4bpp, up to 600 tiles
    const u32 *tilemap; // LZ77, 30x20 u16 entries
};

struct LessonCard
{
    u8 image;       // index into Lesson.images
    u8 level;       // LESSON_LEVEL_*
    u8 type;        // LESSON_CARD_*
    u8 detailImage; // shown on A, or LESSON_NO_IMAGE
    u8 answer;      // LESSON_ANSWER_* (check cards only)
    u8 rightImage;  // result card after a correct answer
    u8 wrongImage;  // result card after a wrong answer
};

struct Lesson
{
    const struct LessonImage *images;
    const struct LessonCard *cards;
    u8 numCards;
    u8 recapImage;  // shown on SELECT, or LESSON_NO_IMAGE
};

// Script special. Reads the lesson id from VAR_0x8004, writes TRUE/FALSE to VAR_RESULT.
void ShowLesson(void);

// Opens a lesson directly and runs exitCallback when the player leaves.
void OpenLessonViewer(u16 lessonId, MainCallback exitCallback);

#ifdef LESSON_DEBUG
// Debug build (make LESSON_DEBUG=1): boot straight into the lesson browser.
void CB2_LessonViewerDebug(void);
#endif

#endif // GUARD_QUIZ_LESSON_VIEWER_H

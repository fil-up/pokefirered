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
// Most cards are split into "items" (a list row, a timeline point, a bullet...).
// One item is always in the spotlight and the rest of the card is dimmed.
//
// Controls:
//   D-pad    move the spotlight to the item in that direction. With nothing
//            further that way, Right/Down turn to the next card and Left/Up
//            to the previous one. Cards without items just turn.
//   A        open the spotlit item's detail, else the card's detail, else next card
//   L / R    jump to the previous / next level
//   SELECT   recap card
//   B        back / exit
// On the final check question Up/Down move through the answers and A confirms
// the highlighted one. Nothing is highlighted on arrival, so mashing A through
// the cards cannot submit an answer by accident. The highlighted answer is
// drawn at full length; the others shrink to make room.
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

#define LESSON_MAX_CHOICES 4
#define LESSON_NO_CHOICE   0xFF

#define LESSON_NO_IMAGE 0xFF
#define LESSON_NO_ITEM  0xFF

#define LESSON_NAV_UP    0
#define LESSON_NAV_DOWN  1
#define LESSON_NAV_LEFT  2
#define LESSON_NAV_RIGHT 3

// A region of a card the D-pad spotlight can land on.
struct LessonItem
{
    u8 x, y;          // top-left pixel
    u8 width, height; // in pixels
    u8 detailImage;   // shown on A while spotlit, or LESSON_NO_IMAGE
    u8 nav[4];        // item reached by LESSON_NAV_*, or LESSON_NO_ITEM to leave the card
};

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
    u8 answer;      // index of the correct choice (check cards only)
    u8 rightImage;  // result card after a correct answer
    u8 wrongImage;  // result card after a wrong answer
    u8 numChoices;  // check cards only
    u8 choiceImages[LESSON_MAX_CHOICES]; // the card redrawn with choice N highlighted
    u8 numItems;    // 0 = no spotlight on this card
    const struct LessonItem *items;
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

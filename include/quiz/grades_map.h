#ifndef GUARD_QUIZ_GRADES_MAP_H
#define GUARD_QUIZ_GRADES_MAP_H

// GRADES -> SELECT opens the town map. While it is open, the map's name box
// shows the place's percent right and its GRADES category.

void QuizGradesMap_Open(MainCallback returnCallback);
void QuizGradesMap_Close(void);
bool8 QuizGradesMap_IsActive(void);
#define QUIZ_GRADES_MAPSEC_NONE 0xFF

// Category of a region map section, or QUIZ_GRADES_MAPSEC_NONE
u8 QuizGradesMap_GetCategory(u16 mapsec);
// "NN%" or "--" for a category
void QuizGradesMap_BufferPercent(u8 *dst, u8 category);

#endif // GUARD_QUIZ_GRADES_MAP_H

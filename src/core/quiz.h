#ifndef MM_QUIZ_H
#define MM_QUIZ_H
#include <stdint.h>
#include "data.h"

enum { AREA_ALL = -1, QUIZ_MAX_IDS = MAX_QUESTIONS, QUIZ_LIST = 2048 };

typedef struct {
    uint8_t answered[QUIZ_MAX_IDS / 8];
    int cat, level;
    uint16_t filter;
    uint16_t list[QUIZ_LIST];
    int nlist, pos;
} Quiz;

void quiz_reset(Quiz *q);
int quiz_next(Quiz *q, int level, int area, int *cat_out);
int quiz_left(const Quiz *q, int level, int area);

#endif

#include <string.h>
#include "quiz.h"
#include "data.h"
#include "rng.h"

static int answered(const Quiz *q, int id)
{
    return id >= 0 && id < QUIZ_MAX_IDS && (q->answered[id >> 3] >> (id & 7) & 1);
}

static int open_id(const Quiz *q, int id)
{
    return !answered(q, id) && (qb.editions[id] & qb.filter);
}

static void mark(Quiz *q, int id)
{
    if (id >= 0 && id < QUIZ_MAX_IDS) q->answered[id >> 3] |= 1 << (id & 7);
}

void quiz_reset(Quiz *q)
{
    memset(q, 0, sizeof *q);
    q->cat = q->level = -1;
}

static int unanswered_in(const Quiz *q, int cat, int level)
{
    int b = cat * NLEVELS + level, n = 0;
    for (uint32_t i = 0; i < qb.count[b]; i++) n += open_id(q, bucket_id(b, (int)i)) != 0;
    return n;
}

static void build_list(Quiz *q, int cat, int level)
{
    int b = cat * NLEVELS + level;
    q->cat = cat;
    q->level = level;
    q->filter = qb.filter;
    q->nlist = 0;
    q->pos = 0;
    for (uint32_t i = 0; i < qb.count[b] && q->nlist < QUIZ_LIST; i++) {
        int id = bucket_id(b, (int)i);
        if (open_id(q, id)) q->list[q->nlist++] = (uint16_t)id;
    }
    for (int i = 0; i < q->nlist; i++) {
        int j = rng() % q->nlist;
        uint16_t t = q->list[j];
        q->list[j] = q->list[i];
        q->list[i] = t;
    }
}

static int take(Quiz *q)
{
    for (int k = 0; k < q->nlist; k++) {
        int id = q->list[q->pos];
        q->pos = (q->pos + 1) % q->nlist;
        if (open_id(q, id)) {
            mark(q, id);
            return id;
        }
    }
    return -1;
}

int quiz_left(const Quiz *q, int level, int area)
{
    if (area != AREA_ALL) return unanswered_in(q, area, level);
    int n = 0;
    for (int c = 0; c < NCATS; c++) n += unanswered_in(q, c, level);
    return n;
}

int quiz_next(Quiz *q, int level, int area, int *cat_out)
{
    int cat = area;
    if (area == AREA_ALL) {
        int cands[NCATS], n = 0;
        for (int c = 0; c < NCATS; c++)
            if (unanswered_in(q, c, level)) cands[n++] = c;
        if (!n) return -1;
        cat = cands[rng() % n];
    }
    if (q->cat != cat || q->level != level || q->filter != qb.filter || q->nlist == 0) build_list(q, cat, level);
    int id = take(q);
    if (id < 0) {
        build_list(q, cat, level);
        id = take(q);
    }
    if (id >= 0 && cat_out) *cat_out = cat;
    return id;
}

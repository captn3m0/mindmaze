#ifndef MM_DATA_H
#define MM_DATA_H
#include <stddef.h>
#include <stdint.h>

enum { GRP_DOORS, GRP_FLOORS, GRP_CEILINGS, GRP_WALLS, GRP_CHARS, GRP_FURN, GRP_COUNT };
enum { NCATS = 9, NLEVELS = 4, NBUCKETS = NCATS * NLEVELS, MAX_QUESTIONS = 10240 };

typedef struct {
    const char *name;
    int x, y, hl, ht, hr, hb;
    int masked;
    uint8_t zones[7];
    int click_id, flags;
} Item;

typedef struct {
    int first, count;
} Group;

typedef struct {
    const char *name, *image;
    uint32_t min, max;
} Award;

typedef struct {
    int n;
    const char **lines;
} Speaker;

typedef struct {
    int mono, scene_w, scene_h;
    int nstrings;
    const char **strings;
    int nitems;
    Item *items;
    Group groups[GRP_COUNT];
    int nawards;
    Award awards[8];
    int first_speaker, nspeakers;
    Speaker *speakers;
    int nui;
    uint16_t *ui_ids;
    const char **ui_text;
    const char *cats[NCATS];
    int nopen, nend;
    const char *open[8], *end[8];
    int nsounds;
    const char *sounds[64];
    int nextra;
    uint32_t extra_va[16];
    const char *extra[16];
    int nstory;
    const char *story_image[16], *story_text[16];
} GameData;

typedef struct {
    uint32_t n;
    uint32_t count[NBUCKETS];
    const uint16_t *ids[NBUCKETS];
    uint32_t *offset;
    uint16_t *id_pool;
    const char *text;
    size_t len;
    char delim;
} QuestionBank;

typedef struct {
    int id;
    char clue[1024];
    char answer[4][256];
} Question;

extern GameData gd;
extern QuestionBank qb;

int data_load(void);
void data_free(void);
const char *data_ui(int res_id);
const char *data_extra(uint32_t va, const char *fallback);
const char *data_story(const char *image);
const Item *data_item(int group, int index);
int questions_parse(const char *text, size_t len);
int question_get(int id, Question *q);
int bucket_id(int bucket, int i);
const Speaker *data_speaker(int id);

#endif

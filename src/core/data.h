#ifndef MM_DATA_H
#define MM_DATA_H
#include <stddef.h>
#include <stdint.h>

enum { GRP_DOORS, GRP_FLOORS, GRP_CEILINGS, GRP_WALLS, GRP_CHARS, GRP_FURN, GRP_COUNT };
enum { NCATS = 9, NLEVELS = 4, NBUCKETS = NCATS * NLEVELS, MAX_QUESTIONS = 49152, MAX_EDITIONS = 15 };
enum { NAWARDS = 6, NOPEN = 2, NEND = 6, FIRST_SPEAKER = 7, NSPEAKERS = 23, MAX_STORY = 16 };

typedef struct {
    char name[16];
    int x, y, hl, ht, hr, hb;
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
    int nitems, theme;
    Item *items;
    Group groups[GRP_COUNT];
    Speaker speakers[NSPEAKERS];
    int nui;
    uint32_t *ui_ids;
    const char **ui_text;
    int nstory;
    const char *story_image[MAX_STORY], *story_text[MAX_STORY];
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
    int nedition, edition;
    char edition_name[MAX_EDITIONS][8];
    uint16_t *editions, filter;
} QuestionBank;

typedef struct {
    int id;
    char clue[1024];
    char answer[4][256];
} Question;

extern GameData gd;
extern QuestionBank qb;
extern const char *const category_names[NCATS];
extern const Award awards[NAWARDS];
extern const char *const open_pages[NOPEN], *const end_pages[NEND];

int data_load(void);
void data_free(void);
const char *data_ui(int res_id);
const char *data_extra(uint32_t key, const char *fallback);
const char *data_story(const char *image);
const Item *data_item(int group, int index);
int data_theme(int on);
int questions_parse(const char *text, size_t len);
int question_get(int id, Question *q);
int bucket_id(int bucket, int i);
void edition_select(int index);
const Speaker *data_speaker(int id);

#endif

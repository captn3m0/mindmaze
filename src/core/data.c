#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "plat.h"

GameData gd;
QuestionBank qb;

static uint8_t *game_buf, *quest_buf;
static char *string_pool;

typedef struct {
    const uint8_t *p, *end;
    int bad;
} Reader;

static unsigned rd8(Reader *r)
{
    if (r->p + 1 > r->end) { r->bad = 1; return 0; }
    return *r->p++;
}

static unsigned rd16(Reader *r)
{
    if (r->p + 2 > r->end) { r->bad = 1; return 0; }
    unsigned v = r->p[0] | r->p[1] << 8;
    r->p += 2;
    return v;
}

static int rds16(Reader *r)
{
    return (int16_t)rd16(r);
}

static uint32_t rd32(Reader *r)
{
    if (r->p + 4 > r->end) { r->bad = 1; return 0; }
    uint32_t v = r->p[0] | r->p[1] << 8 | (uint32_t)r->p[2] << 16 | (uint32_t)r->p[3] << 24;
    r->p += 4;
    return v;
}

static uint32_t le32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static const char *rdstr(Reader *r)
{
    unsigned i = rd16(r);
    return (int)i < gd.nstrings ? gd.strings[i] : "";
}

static int load_game(void)
{
    size_t len;
    game_buf = plat_file_read("data/game.bin", &len);
    if (!game_buf) { plat_log("data/game.bin missing"); return -1; }
    Reader r = { game_buf, game_buf + len, 0 };
    if (len < 8 || memcmp(game_buf, "MMZG", 4)) { plat_log("data/game.bin: bad magic"); return -1; }
    r.p += 4;
    if (rd16(&r) != 1) { plat_log("data/game.bin: unknown version"); return -1; }
    gd.mono = rd16(&r);
    gd.scene_w = rd16(&r);
    gd.scene_h = rd16(&r);
    gd.nstrings = rd16(&r);
    gd.strings = calloc(gd.nstrings, sizeof *gd.strings);
    string_pool = malloc(len + gd.nstrings);
    if (!gd.strings || !string_pool) return -1;
    char *pool = string_pool;
    for (int i = 0; i < gd.nstrings; i++) {
        unsigned n = rd16(&r);
        if (r.p + n > r.end) { r.bad = 1; break; }
        memcpy(pool, r.p, n);
        pool[n] = 0;
        gd.strings[i] = pool;
        pool += n + 1;
        r.p += n;
    }
    gd.nitems = rd16(&r);
    gd.items = calloc(gd.nitems ? gd.nitems : 1, sizeof *gd.items);
    for (int i = 0; i < gd.nitems; i++) {
        Item *it = &gd.items[i];
        it->name = rdstr(&r);
        it->x = rds16(&r);
        it->y = rds16(&r);
        it->hl = rds16(&r);
        it->ht = rds16(&r);
        it->hr = rds16(&r);
        it->hb = rds16(&r);
        it->masked = rd8(&r);
        for (int z = 0; z < 7; z++) it->zones[z] = rd8(&r);
        it->click_id = rd16(&r);
        it->flags = rd16(&r);
    }
    int ng = rd16(&r);
    for (int i = 0; i < ng; i++) {
        int first = rd16(&r), count = rd16(&r);
        if (i < GRP_COUNT) { gd.groups[i].first = first; gd.groups[i].count = count; }
    }
    gd.nawards = rd16(&r);
    for (int i = 0; i < gd.nawards; i++) {
        Award a;
        a.name = rdstr(&r);
        a.image = rdstr(&r);
        a.min = rd32(&r);
        a.max = rd32(&r);
        if (i < 8) gd.awards[i] = a;
    }
    if (gd.nawards > 8) gd.nawards = 8;
    gd.first_speaker = rd16(&r);
    gd.nspeakers = rd16(&r);
    gd.speakers = calloc(gd.nspeakers ? gd.nspeakers : 1, sizeof *gd.speakers);
    for (int i = 0; i < gd.nspeakers; i++) {
        Speaker *s = &gd.speakers[i];
        s->n = rd16(&r);
        s->lines = calloc(s->n ? s->n : 1, sizeof *s->lines);
        for (int k = 0; k < s->n; k++) s->lines[k] = rdstr(&r);
    }
    gd.nui = rd16(&r);
    gd.ui_ids = calloc(gd.nui ? gd.nui : 1, sizeof *gd.ui_ids);
    gd.ui_text = calloc(gd.nui ? gd.nui : 1, sizeof *gd.ui_text);
    for (int i = 0; i < gd.nui; i++) {
        gd.ui_ids[i] = rd16(&r);
        gd.ui_text[i] = rdstr(&r);
    }
    int nc = rd16(&r);
    for (int i = 0; i < nc; i++) {
        const char *s = rdstr(&r);
        if (i < NCATS) gd.cats[i] = s;
    }
    gd.nopen = rd16(&r);
    for (int i = 0; i < gd.nopen; i++) {
        const char *s = rdstr(&r);
        if (i < 8) gd.open[i] = s;
    }
    gd.nend = rd16(&r);
    for (int i = 0; i < gd.nend; i++) {
        const char *s = rdstr(&r);
        if (i < 8) gd.end[i] = s;
    }
    if (gd.nopen > 8) gd.nopen = 8;
    if (gd.nend > 8) gd.nend = 8;
    gd.nsounds = rd16(&r);
    for (int i = 0; i < gd.nsounds; i++) {
        const char *s = rdstr(&r);
        if (i < 64) gd.sounds[i] = s;
    }
    if (gd.nsounds > 64) gd.nsounds = 64;
    if (r.p < r.end) {
        int ne = rd16(&r);
        for (int i = 0; i < ne; i++) {
            uint32_t va = rd32(&r);
            const char *s = rdstr(&r);
            if (gd.nextra < 16) {
                gd.extra_va[gd.nextra] = va;
                gd.extra[gd.nextra++] = s;
            }
        }
    }
    if (r.p < r.end) {
        int np = rd16(&r);
        for (int i = 0; i < np; i++) {
            const char *img = rdstr(&r), *text = rdstr(&r);
            if (gd.nstory < 16 && *text) {
                gd.story_image[gd.nstory] = img;
                gd.story_text[gd.nstory++] = text;
            }
        }
    }
    if (r.bad || gd.nitems < 72 || gd.nawards < 6) {
        plat_log("data/game.bin: truncated or inconsistent");
        return -1;
    }
    return 0;
}

static int load_questions(void)
{
    size_t len;
    quest_buf = plat_file_read("data/questions.bin", &len);
    if (!quest_buf) { plat_log("data/questions.bin missing"); return -1; }
    Reader r = { quest_buf, quest_buf + len, 0 };
    if (len < 16 || memcmp(quest_buf, "MMZQ", 4)) { plat_log("data/questions.bin: bad magic"); return -1; }
    r.p += 4;
    if (rd16(&r) != 1 || rd16(&r) != NCATS || rd16(&r) != NLEVELS) {
        plat_log("data/questions.bin: unexpected layout");
        return -1;
    }
    rd16(&r);
    qb.nids = rd32(&r);
    uint32_t total = 0;
    for (int b = 0; b < NBUCKETS; b++) {
        qb.count[b] = rd32(&r);
        total += qb.count[b];
    }
    for (int b = 0; b < NBUCKETS; b++) {
        qb.ids[b] = (const uint16_t *)r.p;
        r.p += 2 * qb.count[b];
    }
    qb.offset = (const uint32_t *)r.p;
    r.p += 4 * (size_t)qb.nids;
    qb.record_bytes = rd32(&r);
    qb.records = r.p;
    if (r.bad || r.p + qb.record_bytes > r.end || total == 0) {
        plat_log("data/questions.bin: truncated");
        return -1;
    }
    return 0;
}

int data_load(void)
{
    memset(&gd, 0, sizeof gd);
    memset(&qb, 0, sizeof qb);
    if (load_game() || load_questions()) return -1;
    return 0;
}

void data_free(void)
{
    for (int i = 0; i < gd.nspeakers; i++) free((void *)gd.speakers[i].lines);
    free(gd.speakers);
    free(gd.items);
    free(gd.strings);
    free(gd.ui_ids);
    free((void *)gd.ui_text);
    free(string_pool);
    plat_free(game_buf);
    plat_free(quest_buf);
    memset(&gd, 0, sizeof gd);
    memset(&qb, 0, sizeof qb);
}

const char *data_ui(int res_id)
{
    for (int i = 0; i < gd.nui; i++)
        if (gd.ui_ids[i] == res_id) return gd.ui_text[i];
    return "";
}

const char *data_extra(uint32_t va, const char *fallback)
{
    for (int i = 0; i < gd.nextra; i++)
        if (gd.extra_va[i] == va) return gd.extra[i];
    return fallback;
}

const char *data_story(const char *image)
{
    for (int i = 0; i < gd.nstory; i++)
        if (!strcmp(gd.story_image[i], image)) return gd.story_text[i];
    return NULL;
}

const Item *data_item(int group, int index)
{
    const Group *g = &gd.groups[group];
    if (index < 0 || index >= g->count) return NULL;
    return &gd.items[g->first + index];
}

const Speaker *data_speaker(int id)
{
    int i = id - gd.first_speaker;
    return i >= 0 && i < gd.nspeakers ? &gd.speakers[i] : NULL;
}

int bucket_id(int bucket, int i)
{
    const uint8_t *p = (const uint8_t *)qb.ids[bucket] + 2 * i;
    return p[0] | p[1] << 8;
}

static void copy_text(char *dst, size_t cap, const uint8_t *src, unsigned n)
{
    if (n >= cap) n = (unsigned)cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

int question_get(int id, Question *q)
{
    if (id < 0 || (uint32_t)id >= qb.nids) return -1;
    uint32_t off = le32((const uint8_t *)qb.offset + 4 * id);
    if (off == 0xffffffffu || off >= qb.record_bytes) return -1;
    Reader r = { qb.records + off, qb.records + qb.record_bytes, 0 };
    q->id = id;
    q->type = rd8(&r);
    for (int i = 0; i < 5; i++) {
        unsigned n = rd16(&r);
        if (r.p + n > r.end) return -1;
        if (i == 0) copy_text(q->clue, sizeof q->clue, r.p, n);
        else copy_text(q->answer[i - 1], sizeof q->answer[0], r.p, n);
        r.p += n;
    }
    return r.bad ? -1 : 0;
}

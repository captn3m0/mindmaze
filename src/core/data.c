#include <ctype.h>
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

typedef struct {
    const char *p, *end;
    char delim;
} Csv;

// One RFC 4180 field: quotes, doubled quotes, CR/LF/CRLF ends; *eol is set at a row end or EOF
static size_t csv_field(Csv *c, char *out, size_t cap, int *eol)
{
    size_t n = 0;
    int quoted = c->p < c->end && *c->p == '"';
    *eol = 1;
    if (quoted) c->p++;
    while (c->p < c->end) {
        char ch = *c->p++;
        if (quoted && ch == '"') {
            if (c->p < c->end && *c->p == '"') c->p++;
            else { quoted = 0; continue; }
        } else if (quoted && ch == '\r') {
            if (c->p < c->end && *c->p == '\n') continue;
            ch = '\n';
        } else if (!quoted && ch == c->delim) {
            *eol = 0;
            break;
        } else if (!quoted && (ch == '\r' || ch == '\n')) {
            if (ch == '\r' && c->p < c->end && *c->p == '\n') c->p++;
            break;
        }
        if (n + 1 < cap) out[n] = ch;
        n++;
    }
    if (cap) out[n < cap ? n : cap - 1] = 0;
    return n;
}

static char detect_delim(const char *p, const char *end)
{
    static const char d[3] = { ',', ';', '\t' };
    int n[3] = { 0, 0, 0 }, q = 0, best = 0;
    for (; p < end && (q || (*p != '\n' && *p != '\r')); p++) {
        if (*p == '"') q = !q;
        for (int i = 0; i < 3; i++) n[i] += !q && *p == d[i];
    }
    for (int i = 1; i < 3; i++)
        if (n[i] > n[best]) best = i;
    return d[best];
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
    return s;
}

static int cat_index(const char *s)
{
    for (int c = 0; c < NCATS; c++) {
        const char *a = gd.cats[c], *b = s;
        if (!a) continue;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
        if (!*a && !*b) return c;
    }
    return -1;
}

int questions_parse(const char *text, size_t len)
{
    free(qb.offset);
    free(qb.id_pool);
    memset(&qb, 0, sizeof qb);
    if (len >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) text += 3, len -= 3;
    Csv c = { text, text + len, detect_delim(text, text + len) };
    qb.text = text;
    qb.len = len;
    qb.delim = c.delim;
    qb.offset = malloc(MAX_QUESTIONS * sizeof *qb.offset);
    uint8_t *bucket = malloc(MAX_QUESTIONS);
    if (!qb.offset || !bucket) { free(bucket); return -1; }
    int eol, row = 1, bad = 0, first_bad = 0;
    do csv_field(&c, NULL, 0, &eol); while (!eol);
    while (c.p < c.end) {
        const char *start = c.p;
        char cat[64], lv[8];
        size_t tlen[5] = { 0 }, total = 0;
        int nf = 0;
        row++;
        do {
            size_t n = csv_field(&c, nf == 0 ? cat : nf == 1 ? lv : NULL, nf == 0 ? sizeof cat : nf == 1 ? sizeof lv : 0, &eol);
            if (nf >= 2 && nf < 7) tlen[nf - 2] = n;
            total += n;
            nf++;
        } while (!eol);
        if (!total) continue;
        char *l = nf > 1 ? trim(lv) : "";
        int k = cat_index(trim(cat)), ok = nf >= 7 && k >= 0 && l[0] >= '1' && l[0] <= '0' + NLEVELS && !l[1];
        for (int i = 0; i < 5; i++) ok = ok && tlen[i];
        if (!ok) {
            if (!bad++) first_bad = row;
            continue;
        }
        if (qb.n == MAX_QUESTIONS) {
            plat_log("data/questions.csv: more than %d questions, the rest are ignored", MAX_QUESTIONS);
            break;
        }
        qb.offset[qb.n] = (uint32_t)(start - text);
        bucket[qb.n++] = (uint8_t)(k * NLEVELS + l[0] - '1');
    }
    if (bad) plat_log("data/questions.csv: skipped %d bad rows, the first is row %d", bad, first_bad);
    qb.id_pool = qb.n ? malloc(qb.n * sizeof *qb.id_pool) : NULL;
    if (!qb.id_pool) {
        free(bucket);
        plat_log("data/questions.csv: no questions");
        return -1;
    }
    uint32_t next[NBUCKETS], pos = 0;
    for (uint32_t i = 0; i < qb.n; i++) qb.count[bucket[i]]++;
    for (int b = 0; b < NBUCKETS; b++) {
        next[b] = pos;
        qb.ids[b] = qb.id_pool + pos;
        pos += qb.count[b];
    }
    for (uint32_t i = 0; i < qb.n; i++) qb.id_pool[next[bucket[i]]++] = (uint16_t)i;
    free(bucket);
    return 0;
}

static int load_questions(void)
{
    size_t len;
    quest_buf = plat_file_read("data/questions.csv", &len);
    if (!quest_buf) { plat_log("data/questions.csv missing, rebuild the asset pack"); return -1; }
    return questions_parse((const char *)quest_buf, len);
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
    free(qb.offset);
    free(qb.id_pool);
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
    return qb.ids[bucket][i];
}

static const uint16_t cp1252[32] = {
    0x20ac, 0, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17d, 0,
    0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0, 0x17e, 0x178,
};

static int utf8_valid(const uint8_t *s)
{
    int n = s[0] < 0x80 ? 1 : s[0] < 0xc2 ? 0 : s[0] < 0xe0 ? 2 : s[0] < 0xf0 ? 3 : s[0] < 0xf5 ? 4 : 0;
    for (int i = 1; i < n; i++)
        if ((s[i] & 0xc0) != 0x80) return 0;
    return n;
}

static void to_utf8(char *dst, size_t cap, const char *src)
{
    const uint8_t *s = (const uint8_t *)src;
    size_t o = 0;
    while (*s) {
        uint8_t tmp[3];
        const uint8_t *from = s;
        int n = utf8_valid(s);
        if (n) {
            s += n;
        } else {
            unsigned cp = *s >= 0xa0 ? *s : cp1252[*s - 0x80];
            if (!cp) cp = '?';
            if (cp < 0x80) {
                tmp[0] = (uint8_t)cp;
                n = 1;
            } else if (cp < 0x800) {
                tmp[0] = (uint8_t)(0xc0 | cp >> 6);
                tmp[1] = (uint8_t)(0x80 | (cp & 0x3f));
                n = 2;
            } else {
                tmp[0] = (uint8_t)(0xe0 | cp >> 12);
                tmp[1] = (uint8_t)(0x80 | (cp >> 6 & 0x3f));
                tmp[2] = (uint8_t)(0x80 | (cp & 0x3f));
                n = 3;
            }
            from = tmp;
            s++;
        }
        if (o + (size_t)n >= cap) break;
        memcpy(dst + o, from, (size_t)n);
        o += (size_t)n;
    }
    dst[o] = 0;
}

int question_get(int id, Question *q)
{
    static char raw[sizeof ((Question *)0)->clue];
    if (id < 0 || (uint32_t)id >= qb.n) return -1;
    Csv c = { qb.text + qb.offset[id], qb.text + qb.len, qb.delim };
    int eol;
    csv_field(&c, NULL, 0, &eol);
    csv_field(&c, NULL, 0, &eol);
    for (int i = 0; i < 5; i++) {
        csv_field(&c, raw, sizeof raw, &eol);
        if (i == 0) to_utf8(q->clue, sizeof q->clue, raw);
        else to_utf8(q->answer[i - 1], sizeof q->answer[0], raw);
    }
    q->id = id;
    return 0;
}

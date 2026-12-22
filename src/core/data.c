#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "rng.h"
#include "plat.h"

GameData gd;
QuestionBank qb;

const char *const category_names[NCATS] = {
    "Physical Science and Technology", "Life Science", "Geography", "History", "Social Science",
    "Religion and Philosophy", "Art, Language, and Literature", "Performing Arts", "Sports, Hobbies, and Pets",
};

const Award awards[NAWARDS] = {
    { "No Award", "AWARD", 0, 2499 },
    { "Pupil", "RIBBON", 2500, 4999 },
    { "Student", "MEDAL", 5000, 9999 },
    { "Honor Student", "RING", 10000, 14999 },
    { "Scholar", "TROPHY", 15000, 19999 },
    { "Master Scholar Of MindMaze", "TROPHY", 20000, 32000 },
};

const char *const open_pages[NOPEN] = { "OPEN1", "OPEN2" };
const char *const end_pages[NEND] = { "END1", "END2", "END3", "END4", "END5", "END6" };

static uint8_t *quest_buf;
static char *ui_buf, *story_buf, *speech_buf[NSPEAKERS];

// Text files: a BOM is skipped, CRLF and CR become LF, spaces before a line end are dropped
static char *load_text(const char *path)
{
    size_t n;
    char *raw = plat_file_read(path, &n);
    if (!raw) return NULL;
    char *t = malloc(n + 1), *o = t;
    const char *p = raw, *end = raw + n;
    if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (; t && p < end; p++) {
        char c = *p;
        if (c == '\r') {
            if (p + 1 < end && p[1] == '\n') p++;
            c = '\n';
        }
        if (c == '\n')
            while (o > t && (o[-1] == ' ' || o[-1] == '\t')) o--;
        *o++ = c;
    }
    while (t && o > t && (o[-1] == ' ' || o[-1] == '\t')) o--;
    if (t) *o = 0;
    plat_free(raw);
    return t;
}

static int load_ui(void)
{
    ui_buf = load_text("data/ui.txt");
    if (!ui_buf) { plat_log("data/ui.txt missing, rebuild the asset pack"); return -1; }
    int lines = 1;
    for (const char *p = ui_buf; *p; p++) lines += *p == '\n';
    gd.ui_ids = malloc(lines * sizeof *gd.ui_ids);
    gd.ui_text = malloc(lines * sizeof *gd.ui_text);
    if (!gd.ui_ids || !gd.ui_text) return -1;
    for (char *line = ui_buf, *next; line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        char *end, *v = strchr(line, '=');
        unsigned long key = strtoul(line, &end, 16);
        if (!v || end == line) continue;
        while (end < v && (*end == ' ' || *end == '\t')) end++;
        if (end != v) continue;
        v++;
        while (*v == ' ' || *v == '\t') v++;
        gd.ui_ids[gd.nui] = (uint32_t)key;
        gd.ui_text[gd.nui++] = v;
    }
    return 0;
}

static int split_blocks(char *t, const char **out, int max)
{
    int n = 0;
    while (*t) {
        while (*t == '\n') t++;
        if (!*t) break;
        char *e = strstr(t, "\n\n");
        if (n < max) out[n++] = t;
        if (!e) {
            size_t k = strlen(t);
            while (k && t[k - 1] == '\n') t[--k] = 0;
            break;
        }
        *e = 0;
        t = e + 1;
    }
    return n;
}

static void load_speech(void)
{
    char path[32];
    int missing = 0;
    for (int i = 0; i < NSPEAKERS; i++) {
        snprintf(path, sizeof path, "data/speech/%02d.txt", FIRST_SPEAKER + i);
        char *t = speech_buf[i] = load_text(path);
        if (!t) { missing++; continue; }
        int max = 1;
        for (const char *p = t; *p; p++) max += p[0] == '\n' && p[1] == '\n';
        Speaker *s = &gd.speakers[i];
        s->lines = malloc(max * sizeof *s->lines);
        if (s->lines) s->n = split_blocks(t, s->lines, max);
    }
    if (missing) plat_log("data/speech: %d of %d files missing", missing, NSPEAKERS);
}

static void story_marks(char *s)
{
    char *o = s;
    int nl = 2, narr = 0;
    for (const char *p = s; *p; p++) {
        if (*p == '\n') {
            if (nl++ < 2) *o++ = '\n';
            continue;
        }
        if (nl >= 2 && (narr = *p == '*')) {
            nl = 0;
            *o++ = 1;
            continue;
        }
        nl = 0;
        if (narr && *p == '*' && (!p[1] || (p[1] == '\n' && p[2] == '\n'))) continue;
        *o++ = *p;
    }
    *o = 0;
}

static void load_story(void)
{
    char *img[MAX_STORY], *txt[MAX_STORY];
    int k = 0;
    story_buf = load_text("data/story.txt");
    if (!story_buf) { plat_log("data/story.txt missing, story pages show only images"); return; }
    for (char *p = story_buf; p && *p;) {
        char *next = strchr(p, '\n');
        size_t n = next ? (size_t)(next - p) : strlen(p);
        if (n > 2 && p[0] == '[' && p[n - 1] == ']' && k < MAX_STORY) {
            if (p > story_buf) p[-1] = 0;
            p[n - 1] = 0;
            img[k] = p + 1;
            txt[k++] = next ? next + 1 : p + n;
        }
        p = next ? next + 1 : NULL;
    }
    for (int i = 0; i < k; i++) {
        size_t n = strlen(txt[i]);
        while (n && txt[i][n - 1] == '\n') txt[i][--n] = 0;
        story_marks(txt[i]);
        if (!*txt[i]) continue;
        gd.story_image[gd.nstory] = img[i];
        gd.story_text[gd.nstory++] = txt[i];
    }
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

static int find_name(const char *const *names, int n, const char *s)
{
    for (int i = 0; i < n; i++) {
        const char *a = names[i], *b = s;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
        if (!*a && !*b) return i;
    }
    return -1;
}

// bit MAX_EDITIONS is "All", bits below it index edition_name
static uint16_t edition_mask(char *list)
{
    uint16_t mask = 0;
    for (char *tok = strtok(list, " "); tok; tok = strtok(NULL, " ")) {
        int k = 0;
        if (!strcmp(tok, "*")) {
            k = MAX_EDITIONS;
        } else {
            while (k < qb.nedition && strcmp(qb.edition_name[k], tok)) k++;
            if (k == MAX_EDITIONS) continue;
            if (k == qb.nedition) snprintf(qb.edition_name[qb.nedition++], sizeof qb.edition_name[0], "%s", tok);
        }
        mask |= (uint16_t)(1u << k);
    }
    return mask;
}

static void sort_editions(void)
{
    for (int i = 1; i < qb.nedition; i++) {
        for (int j = i; j && strcmp(qb.edition_name[j - 1], qb.edition_name[j]) > 0; j--) {
            char t[8];
            memcpy(t, qb.edition_name[j], 8);
            memcpy(qb.edition_name[j], qb.edition_name[j - 1], 8);
            memcpy(qb.edition_name[j - 1], t, 8);
            for (uint32_t q = 0; q < qb.n; q++) {
                unsigned m = qb.editions[q], x = (m >> j ^ m >> (j - 1)) & 1;
                qb.editions[q] = (uint16_t)(m ^ (x << j | x << (j - 1)));
            }
        }
    }
}

void edition_select(int index)
{
    qb.edition = index >= 0 && index < qb.nedition ? index : qb.nedition;
    qb.filter = (uint16_t)(1u << (qb.edition < qb.nedition ? qb.edition : MAX_EDITIONS));
}

int questions_parse(const char *text, size_t len)
{
    free(qb.offset);
    free(qb.id_pool);
    free(qb.editions);
    memset(&qb, 0, sizeof qb);
    if (len >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) text += 3, len -= 3;
    Csv c = { text, text + len, detect_delim(text, text + len) };
    qb.text = text;
    qb.len = len;
    qb.delim = c.delim;
    qb.offset = malloc(MAX_QUESTIONS * sizeof *qb.offset);
    qb.editions = malloc(MAX_QUESTIONS * sizeof *qb.editions);
    uint8_t *bucket = malloc(MAX_QUESTIONS);
    if (!qb.offset || !qb.editions || !bucket) { free(bucket); return -1; }
    int eol, row = 1, bad = 0, first_bad = 0;
    do csv_field(&c, NULL, 0, &eol); while (!eol);
    while (c.p < c.end) {
        const char *start = c.p;
        char cat[64], lv[8], ed[96] = "", pool[16] = "";
        size_t tlen[5] = { 0 }, total = 0;
        int nf = 0;
        row++;
        do {
            size_t n = csv_field(&c, nf == 0 ? cat : nf == 1 ? lv : nf == 7 ? ed : nf == 8 ? pool : NULL,
                                 nf == 0 ? sizeof cat : nf == 1 ? sizeof lv : nf == 7 ? sizeof ed : nf == 8 ? sizeof pool : 0, &eol);
            if (nf >= 2 && nf < 7) tlen[nf - 2] = n;
            total += n;
            nf++;
        } while (!eol);
        if (!total) continue;
        char *l = nf > 1 ? trim(lv) : "";
        int k = find_name(category_names, NCATS, trim(cat)), ok = nf >= 7 && k >= 0 && l[0] >= '1' && l[0] <= '0' + NLEVELS && !l[1];
        for (int i = 0; i < 5; i++) ok = ok && (tlen[i] || (i >= 2 && *pool));
        if (!ok) {
            if (!bad++) first_bad = row;
            continue;
        }
        if (qb.n == MAX_QUESTIONS) {
            plat_log("data/questions.csv: more than %d questions, the rest are ignored", MAX_QUESTIONS);
            break;
        }
        qb.offset[qb.n] = (uint32_t)(start - text);
        uint16_t mask = edition_mask(ed);
        qb.editions[qb.n] = mask ? mask : 0xffff;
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
    sort_editions();
    edition_select(qb.nedition);
    return 0;
}

static const char *const group_names[GRP_COUNT] = { "doors", "floors", "ceilings", "walls", "characters", "furniture" };

static Item *spare_items;
static Group spare_groups[GRP_COUNT];
static void load_theme(void);

static int load_items(const char *path)
{
    size_t len;
    char *buf = plat_file_read(path, &len);
    if (!buf) { plat_log("%s missing, rebuild the asset pack", path); return -1; }
    const char *text = buf;
    if (len >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) text += 3, len -= 3;
    Csv c = { text, text + len, detect_delim(text, text + len) };
    int cap = 1, eol, row = 1, bad = 0, first_bad = 0, n = 0;
    for (size_t i = 0; i < len; i++) cap += text[i] == '\n' || text[i] == '\r';
    Item *tmp = calloc((size_t)cap, sizeof *tmp);
    uint8_t *grp = malloc((size_t)cap);
    do csv_field(&c, NULL, 0, &eol); while (!eol);
    while (tmp && grp && c.p < c.end) {
        char f[11][32];
        int nf = 0;
        size_t total = 0;
        row++;
        do {
            total += csv_field(&c, nf < 11 ? f[nf] : NULL, nf < 11 ? sizeof f[0] : 0, &eol);
            nf++;
        } while (!eol);
        if (!total) continue;
        int g = nf >= 11 ? find_name(group_names, GRP_COUNT, trim(f[0])) : -1;
        const char *name = nf >= 11 ? trim(f[1]) : "";
        if (g < 0 || !*name) {
            if (!bad++) first_bad = row;
            continue;
        }
        Item *it = &tmp[n];
        int *v[6] = { &it->x, &it->y, &it->hl, &it->ht, &it->hr, &it->hb };
        snprintf(it->name, sizeof it->name, "%s", name);
        for (int k = 0; k < 6; k++) *v[k] = (int)strtol(f[2 + k], NULL, 10);
        for (const char *z = f[8]; *z; z++)
            if (*z >= '0' && *z <= '6') it->zones[*z - '0'] = 1;
        it->click_id = (int)strtol(f[9], NULL, 10);
        it->flags = (int)strtol(f[10], NULL, 10);
        grp[n++] = (uint8_t)g;
    }
    plat_free(buf);
    if (bad) plat_log("%s: skipped %d bad rows, the first is row %d", path, bad, first_bad);
    gd.items = tmp && grp ? malloc((size_t)(n ? n : 1) * sizeof *gd.items) : NULL;
    int next[GRP_COUNT], pos = 0, ok = gd.items != NULL;
    for (int i = 0; ok && i < n; i++) gd.groups[grp[i]].count++;
    for (int g = 0; g < GRP_COUNT; g++) {
        gd.groups[g].first = next[g] = pos;
        pos += gd.groups[g].count;
        ok = ok && gd.groups[g].count > 0;
    }
    for (int i = 0; ok && i < n; i++) gd.items[next[grp[i]]++] = tmp[i];
    gd.nitems = n;
    free(tmp);
    free(grp);
    if (!ok || gd.groups[GRP_DOORS].count < 5 || gd.groups[GRP_FURN].count > 64) {
        plat_log("%s: every group needs items, with 5 doors and at most 64 furniture", path);
        return -1;
    }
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
    if (load_items("data/items.csv") || load_ui() || load_questions()) return -1;
    load_theme();
    load_speech();
    load_story();
    return 0;
}

void data_free(void)
{
    for (int i = 0; i < NSPEAKERS; i++) {
        free((void *)gd.speakers[i].lines);
        free(speech_buf[i]);
        speech_buf[i] = NULL;
    }
    free(gd.items);
    free(spare_items);
    spare_items = NULL;
    free(gd.ui_ids);
    free((void *)gd.ui_text);
    free(ui_buf);
    free(story_buf);
    free(qb.offset);
    free(qb.id_pool);
    free(qb.editions);
    plat_free(quest_buf);
    ui_buf = story_buf = NULL;
    quest_buf = NULL;
    memset(&gd, 0, sizeof gd);
    memset(&qb, 0, sizeof qb);
}

const char *data_ui(int res_id)
{
    return data_extra((uint32_t)res_id, "");
}

const char *data_extra(uint32_t key, const char *fallback)
{
    for (int i = 0; i < gd.nui; i++)
        if (gd.ui_ids[i] == key) return gd.ui_text[i];
    return fallback;
}

const char *data_story(const char *image)
{
    for (int i = 0; i < gd.nstory; i++)
        if (!strcmp(gd.story_image[i], image)) return gd.story_text[i];
    return NULL;
}

static void swap_items(void)
{
    Item *items = gd.items;
    gd.items = spare_items;
    spare_items = items;
    for (int g = 0; g < GRP_COUNT; g++) {
        Group t = gd.groups[g];
        gd.groups[g] = spare_groups[g];
        spare_groups[g] = t;
    }
}

static void load_theme(void)
{
    size_t len;
    char *probe = plat_file_read("data/items93.csv", &len);
    if (!probe) return;
    plat_free(probe);
    int n = gd.nitems;
    swap_items();
    memset(gd.groups, 0, sizeof gd.groups);
    if (load_items("data/items93.csv")) {
        free(gd.items);
        gd.items = NULL;
    }
    swap_items();
    gd.nitems = n;
}

int data_theme(int on)
{
    if (!on == !gd.theme || (on && !spare_items)) return 0;
    swap_items();
    gd.theme = !!on;
    return 1;
}

const Item *data_item(int group, int index)
{
    const Group *g = &gd.groups[group];
    if (index < 0 || index >= g->count) return NULL;
    return &gd.items[g->first + index];
}

const Speaker *data_speaker(int id)
{
    int i = id - FIRST_SPEAKER;
    return i >= 0 && i < NSPEAKERS ? &gd.speakers[i] : NULL;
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

// rows without wrong answers draw them like the 1993 game, from the answers of nearby rows
static void draw_wrong(int id, Question *q, const char *pool)
{
    static char raw[sizeof q->answer[0]];
    int back = atoi(pool), eol;
    const char *colon = strchr(pool, ':');
    int first = id - back, size = colon ? atoi(colon + 1) : 0;
    if (first < 0) first = 0;
    if ((uint32_t)(first + size) > qb.n) size = (int)qb.n - first;
    for (int i = 1, tries = 0; i < 4 && size > 0 && tries < 400; tries++) {
        int row = first + (tries < 300 ? (int)(rng() % size) : tries % size);
        Csv c = { qb.text + qb.offset[row], qb.text + qb.len, qb.delim };
        for (int f = 0; f < 3; f++) csv_field(&c, NULL, 0, &eol);
        csv_field(&c, raw, sizeof raw, &eol);
        to_utf8(q->answer[i], sizeof q->answer[0], raw);
        int k = 0;
        while (k < i && strcmp(q->answer[k], q->answer[i])) k++;
        if (k == i) i++;
        else q->answer[i][0] = 0;
    }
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
    if (!q->answer[1][0]) {
        char pool[16] = "";
        csv_field(&c, NULL, 0, &eol);
        if (!eol) csv_field(&c, pool, sizeof pool, &eol);
        draw_wrong(id, q, pool);
    }
    q->id = id;
    return 0;
}

#include <stdio.h>
#include <string.h>
#include "data.h"
#include "maze.h"
#include "quiz.h"
#include "rng.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int reach(Maze *m)
{
    int seen[MAZE_H][MAZE_W] = { { 0 } }, qx[100], qy[100], head = 0, tail = 0, n = 0;
    static const int dx[4] = { 0, 0, 1, -1 }, dy[4] = { -1, 1, 0, 0 };
    qx[tail] = m->sx; qy[tail++] = m->sy; seen[m->sy][m->sx] = 1;
    while (head < tail) {
        int x = qx[head], y = qy[head++];
        n++;
        Room *r = maze_at(m, x, y);
        for (int d = 0; d < 4; d++) {
            if (!maze_has_door(r, d)) continue;
            int nx = x + dx[d], ny = y + dy[d];
            Room *o = maze_at(m, nx, ny);
            CHECK(o && maze_has_door(o, opposite(d)), "door %d at %d,%d not mirrored", d, x, y);
            if (o && !seen[ny][nx]) { seen[ny][nx] = 1; qx[tail] = nx; qy[tail++] = ny; }
        }
    }
    return n;
}

static void test_mazes(void)
{
    for (uint32_t seed = 1; seed <= 2000; seed++) {
        Maze m;
        rng_seed(seed);
        maze_generate(&m);
        int rooms = maze_rooms(&m);
        CHECK(rooms == MAZE_STEPS + 1, "seed %u: %d rooms", seed, rooms);
        CHECK(m.sy == MAZE_H - 1 && maze_at(&m, m.sx, m.sy), "seed %u: start", seed);
        CHECK(reach(&m) == rooms, "seed %u: not connected", seed);
        int stairs = 0;
        for (int y = 0; y < MAZE_H; y++) {
            for (int x = 0; x < MAZE_W; x++) {
                Room *r = maze_at(&m, x, y);
                if (!r) continue;
                if (r->doors & 1 << DIR_STAIRS) {
                    stairs++;
                    CHECK(x == m.ex && y == m.ey && !(r->doors & 1 << DIR_N), "seed %u: stairs room", seed);
                    continue;
                }
                CHECK(r->wall < gd.groups[GRP_WALLS].count && r->ceiling < gd.groups[GRP_CEILINGS].count, "seed %u: ranges", seed);
                CHECK(r->floor == NONE || r->floor < gd.groups[GRP_FLOORS].count, "seed %u: floor", seed);
                CHECK(r->character == NONE || r->character < gd.groups[GRP_CHARS].count, "seed %u: char", seed);
                CHECK(!(r->small >> gd.groups[GRP_FURN].count) && !(r->front >> gd.groups[GRP_FURN].count), "seed %u: furniture", seed);
            }
        }
        CHECK(stairs == 1, "seed %u: %d stairs", seed, stairs);
    }
}

static void test_questions(void)
{
    Question q;
    int ok = 0, total = 0;
    for (int b = 0; b < NBUCKETS; b++) {
        for (uint32_t i = 0; i < qb.count[b]; i++) {
            total++;
            if (question_get(bucket_id(b, (int)i), &q) == 0 && q.clue[0] && q.answer[0][0] && q.answer[3][0]) ok++;
        }
    }
    CHECK(total >= 8000 && ok == total, "questions %d/%d readable", ok, total);
    static Quiz quiz;
    quiz_reset(&quiz);
    int cat = -1, seen = 0, n = quiz_left(&quiz, 1, 3);
    for (int k = 0; k < n; k++) {
        int id = quiz_next(&quiz, 1, 3, &cat);
        CHECK(id >= 0 && cat == 3, "quiz pick %d", k);
        seen++;
    }
    CHECK(seen == n && quiz_next(&quiz, 1, 3, &cat) < 0, "bucket exhausts after %d", n);
    CHECK(quiz_next(&quiz, 1, AREA_ALL, &cat) >= 0 && cat != 3, "all areas skips exhausted category");
}

static void test_editions(void)
{
    static const char t[] = "category,level,question,answer,wrong1,wrong2,wrong3,editions\n"
                            "History,1,Q1,A,B,C,D,2002\nHistory,1,Q2,A,B,C,D,1996 2002 *\n";
    static Quiz quiz;
    int cat;
    CHECK(questions_parse(t, sizeof t - 1) == 0 && qb.nedition == 2 && !strcmp(qb.edition_name[0], "1996") && qb.edition == 2, "editions parsed");
    quiz_reset(&quiz);
    CHECK(quiz_left(&quiz, 0, 3) == 1, "All holds the newest wording only");
    edition_select(1);
    CHECK(quiz_left(&quiz, 0, 3) == 2, "2002 holds both");
    edition_select(0);
    CHECK(quiz_next(&quiz, 0, 3, &cat) == 1 && quiz_next(&quiz, 0, 3, &cat) < 0, "1996 holds one");
}

static void test_pool(void)
{
    static const char t[] = "category,level,question,answer,wrong1,wrong2,wrong3,editions,pool\n"
        "History,1,Q1,A,,,,1993,0:5\nHistory,1,Q2,B,,,,1993,1:5\nHistory,1,Q3,A,,,,1993,2:5\n"
        "History,1,Q4,C,,,,1993,3:5\nHistory,1,Q5,D,,,,1993,4:5\n";
    Question q;
    CHECK(questions_parse(t, sizeof t - 1) == 0 && qb.n == 5, "pool rows kept");
    CHECK(question_get(1, &q) == 0 && !strcmp(q.answer[0], "B"), "pool answer");
    char seen[4] = { q.answer[1][0], q.answer[2][0], q.answer[3][0], 0 };
    CHECK(strlen(seen) == 3 && strchr(seen, 'A') && strchr(seen, 'C') && strchr(seen, 'D'), "pool draw %s", seen);
}

static void test_csv(void)
{
    static const char t1[] = "\xef\xbb\xbf" "category,level,question,answer,wrong1,wrong2,wrong3\r\n"
        "History,1,\"Who said \"\"hi\"\", then left?\",Ann,\"Bob, Jr.\",Cy,Di\r\n"
        "\r\n,,,,,,\r\nNowhere,1,Q,A,B,C,D\r\nhistory,5,Q,A,B,C,D\r\nHistory,2,Q,A,B\r\n"
        " geography ,4,\"Two\r\nlines\",Caf\xe9,\x93q\x94,B,C";
    Question q;
    CHECK(questions_parse(t1, sizeof t1 - 1) == 0 && qb.n == 2, "csv rows %u", qb.n);
    CHECK(qb.count[3 * NLEVELS] == 1 && qb.count[2 * NLEVELS + 3] == 1, "csv buckets");
    CHECK(question_get(0, &q) == 0 && !strcmp(q.clue, "Who said \"hi\", then left?")
          && !strcmp(q.answer[0], "Ann") && !strcmp(q.answer[1], "Bob, Jr.") && !strcmp(q.answer[3], "Di"), "csv quoting");
    CHECK(question_get(1, &q) == 0 && !strcmp(q.clue, "Two\nlines") && !strcmp(q.answer[0], "Caf\xc3\xa9")
          && !strcmp(q.answer[1], "\xe2\x80\x9cq\xe2\x80\x9d") && !strcmp(q.answer[3], "C"), "csv newline, cp1252, EOF");
    static const char t2[] = "category;level;question;answer;wrong1;wrong2;wrong3\rSports, Hobbies, and Pets;3;Q?;Yes;No;Maybe;Never\r";
    CHECK(questions_parse(t2, sizeof t2 - 1) == 0 && qb.n == 1 && qb.count[8 * NLEVELS + 2] == 1, "csv semicolons, CR");
    CHECK(question_get(0, &q) == 0 && !strcmp(q.clue, "Q?") && !strcmp(q.answer[3], "Never"), "csv last field");
    static const char t3[] = "category\tlevel\tquestion\tanswer\twrong1\twrong2\twrong3\nLife Science\t1\tQ\tA\tB\tC\tD\n";
    CHECK(questions_parse(t3, sizeof t3 - 1) == 0 && qb.n == 1 && qb.count[NLEVELS] == 1, "csv tabs");
    CHECK(questions_parse(t3, 52) != 0, "csv without questions rejected");
}

int main(void)
{
    if (data_load()) { printf("FAIL: no pack (set MM_PACK)\n"); return 1; }
    CHECK(gd.nitems == 70 && gd.groups[GRP_DOORS].count == 5 && !strcmp(data_item(GRP_DOORS, 0)->name, "NDOOR") && gd.groups[GRP_CHARS].count == 22 && gd.groups[GRP_FURN].count == 34, "tables");
    CHECK(gd.nui >= 50 && strstr(data_extra(0x51d2b8, ""), "award") && !strcmp(data_ui(0x7165), "Level"), "ui strings");
    CHECK(data_speaker(7)->n == 5 && data_speaker(29)->n == 1 && strchr(data_speaker(11)->lines[0], '\n'), "speech");
    CHECK(gd.nstory == 8 && data_story("OPEN1")[0] == 1 && strstr(data_story("OPEN1"), "\n\n\x01"), "story");
    test_mazes();
    test_questions();
    test_csv();
    test_editions();
    test_pool();
    printf("%s (%d failures)\n", failures ? "FAILED" : "ok", failures);
    return failures != 0;
}

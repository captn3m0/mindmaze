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
    CHECK(total == 9193 && ok == total, "questions %d/%d readable", ok, total);
    static Quiz quiz;
    quiz_reset(&quiz);
    int cat = -1, seen = 0, n = (int)qb.count[3 * NLEVELS + 1];
    for (int k = 0; k < n; k++) {
        int id = quiz_next(&quiz, 1, 3, &cat);
        CHECK(id >= 0 && cat == 3, "quiz pick %d", k);
        seen++;
    }
    CHECK(seen == n && quiz_next(&quiz, 1, 3, &cat) < 0, "bucket exhausts after %d", n);
    CHECK(quiz_next(&quiz, 1, AREA_ALL, &cat) >= 0 && cat != 3, "all areas skips exhausted category");
}

int main(void)
{
    if (data_load()) { printf("FAIL: no pack (set MM_PACK)\n"); return 1; }
    CHECK(gd.nitems == 72 && gd.groups[GRP_CHARS].count == 22 && gd.groups[GRP_FURN].count == 34, "tables");
    CHECK(gd.nextra == 3 && strstr(data_extra(0x51d2b8, ""), "award"), "extra strings");
    test_mazes();
    test_questions();
    printf("%s (%d failures)\n", failures ? "FAILED" : "ok", failures);
    return failures != 0;
}

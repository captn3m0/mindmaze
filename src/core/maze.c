// Port of the castle generator (0x467715) and room decorator (0x468ded).
#include <string.h>
#include "maze.h"
#include "data.h"
#include "rng.h"

Room *maze_at(Maze *m, int x, int y)
{
    if (x < 0 || y < 0 || x >= MAZE_W || y >= MAZE_H) return NULL;
    return m->rooms[y][x].exists ? &m->rooms[y][x] : NULL;
}

Room *maze_here(Maze *m)
{
    return maze_at(m, m->x, m->y);
}

int maze_has_door(const Room *r, int dir)
{
    return r && (r->doors >> dir & 1);
}

int opposite(int dir)
{
    static const int opp[4] = { DIR_S, DIR_N, DIR_W, DIR_E };
    return dir < 4 ? opp[dir] : dir;
}

static int is_free(Maze *m, int x, int y)
{
    return x >= 0 && y >= 0 && x < MAZE_W && y < MAZE_H && !m->rooms[y][x].exists;
}

static void create(Maze *m, int x, int y)
{
    Room *r = &m->rooms[y][x];
    memset(r, 0, sizeof *r);
    r->exists = 1;
}

static const Item *group_item(int group, int index)
{
    return &gd.items[gd.groups[group].first + index];
}

static int fits(const Item *it, const uint8_t occ[7])
{
    for (int i = 0; i < 7; i++)
        if (occ[i] == 1 && it->zones[i] == 1) return 0;
    return 1;
}

static void occupy(const Item *it, uint8_t occ[7])
{
    for (int i = 0; i < 7; i++)
        if (it->zones[i] == 1) occ[i] = 1;
}

static int pick_character(const uint8_t *occ)
{
    int c = NONE;
    for (int tries = 25; tries; tries--) {
        if (c != NONE) break;
        c = rng() % gd.groups[GRP_CHARS].count;
        if (!fits(group_item(GRP_CHARS, c), occ)) c = NONE;
    }
    return c;
}

static void decorate(Room *r, int is_start)
{
    if (r->doors & 1 << DIR_STAIRS) {
        r->wall = 0;
        r->floor = r->ceiling = r->character = NONE;
        if (gd.theme) r->floor = r->ceiling = 0;
        return;
    }
    r->wall = rng() % gd.groups[GRP_WALLS].count;
    r->floor = rng() % gd.groups[GRP_FLOORS].count;
    r->ceiling = rng() % gd.groups[GRP_CEILINGS].count;
    if (gd.theme) r->ceiling = r->wall;
    uint8_t occ[7] = { 0 };
    if (r->doors & 1 << DIR_N) occ[6] = 1;
    if (r->doors & 1 << DIR_E) occ[3] = 1;
    if (r->doors & 1 << DIR_W) occ[2] = 1;
    int ndoors = 0;
    for (int d = 0; d < 5; d++) ndoors += r->doors >> d & 1;
    if (ndoors < 2 && !is_start) {
        r->character = NONE;
    } else {
        r->character = pick_character(occ);
        if (r->character == NONE) {
            uint8_t only_centre[7] = { 1, 0, 0, 0, 0, 0, 0 };
            r->character = pick_character(only_centre);
        }
        if (r->character == NONE) r->character = 3;
    }
    static const Item nobody;
    const Item *ch = gd.theme && r->character == NONE ? &nobody : group_item(GRP_CHARS, r->character);
    if (ch->flags & 2) r->floor = NONE;
    if (!(ch->flags & 1)) memset(occ, 0, sizeof occ);
    occupy(ch, occ);
    int nf = gd.groups[GRP_FURN].count, none = nf + 100, f;
    if (occ[0] == 0) {
        occ[1] = 1;
        f = none;
        for (int tries = 25; tries; tries--) {
            if (f != none) break;
            f = rng() % nf;
            if (!fits(group_item(GRP_FURN, f), occ)) {
                f = none;
            } else {
                occupy(group_item(GRP_FURN, f), occ);
                r->front |= (uint64_t)1 << f;
            }
        }
    }
    for (int round = 0; round < 5; round++) {
        occ[0] = 1;
        occ[1] = 0;
        f = none;
        for (int tries = 25; tries; tries--) {
            if (f != none) break;
            f = rng() % nf;
            if (!fits(group_item(GRP_FURN, f), occ)) {
                f = none;
            } else {
                occupy(group_item(GRP_FURN, f), occ);
                if (r->small >> f & 1) f = none;
                else r->small |= (uint64_t)1 << f;
            }
        }
    }
}

void maze_redecorate(Maze *m)
{
    for (int i = 0; i < MAZE_W * MAZE_H; i++) {
        int x = i % MAZE_W, y = i / MAZE_W;
        Room *r = &m->rooms[y][x];
        if (!r->exists) continue;
        r->small = r->front = 0;
        decorate(r, x == m->sx && y == m->sy);
    }
}

void maze_generate(Maze *m)
{
    memset(m, 0, sizeof *m);
    int x0 = rng() % MAZE_W, y0 = MAZE_H - 1;
    int x = x0, y = y0, steps = 0, n = MAZE_STEPS;
    int chance = MAZE_STEPS * 100 / (MAZE_W * MAZE_H);
    create(m, x, y);
    Room *cur = &m->rooms[y][x];
    while (n) {
        int up = is_free(m, x, y - 1), down = is_free(m, x, y + 1);
        int left = is_free(m, x - 1, y), right = is_free(m, x + 1, y);
        int cnt = up + down + left + right;
        if (cnt == 0 || (cnt < 3 && steps > 4 && rng() % 100 < chance)) {
            do {
                x = rng() % MAZE_W;
                y = rng() % MAZE_H;
            } while (!m->rooms[y][x].exists);
            cur = &m->rooms[y][x];
            steps = 0;
            continue;
        }
        int dir = -1;
        do {
            switch (rng() & 3) {
            case 0: if (up) { dir = DIR_N; y--; } break;
            case 1: if (down) { dir = DIR_S; y++; } break;
            case 2: if (right) { dir = DIR_E; x++; } break;
            default: if (left) { dir = DIR_W; x--; } break;
            }
        } while (dir < 0);
        create(m, x, y);
        cur->doors |= 1 << dir;
        cur = &m->rooms[y][x];
        cur->doors |= 1 << opposite(dir);
        n--;
        steps++;
    }
    if (x == x0 || y == y0) {
        int found = 0;
        for (int yy = 0; yy < MAZE_H && !found; yy++)
            for (int xx = 0; xx < MAZE_W && !found; xx++)
                if (m->rooms[yy][xx].exists) { x = xx; y = yy; found = 1; }
        cur = &m->rooms[y][x];
    }
    while (cur->doors & 1 << DIR_N) {
        y--;
        cur = &m->rooms[y][x];
    }
    cur->doors |= 1 << DIR_STAIRS;
    m->sx = m->x = x0;
    m->sy = m->y = y0;
    m->ex = x;
    m->ey = y;
    m->rooms[y0][x0].visited = 1;
    for (int i = 0; i < MAZE_W * MAZE_H; i++) {
        Room *r = &m->rooms[i / MAZE_W][i % MAZE_W];
        if (r->exists) decorate(r, i % MAZE_W == x0 && i / MAZE_W == y0);
    }
    for (int i = 0; i < NMATCHES; i++) m->matches[i] = 1;
    m->lit = 0;
}

int maze_walk(Maze *m, int dir)
{
    static const int dx[4] = { 0, 0, 1, -1 }, dy[4] = { -1, 1, 0, 0 };
    Room *r = maze_here(m);
    if (!r || dir > DIR_W || !maze_has_door(r, dir)) return 0;
    Room *next = maze_at(m, m->x + dx[dir], m->y + dy[dir]);
    if (!next) return 0;
    m->x += dx[dir];
    m->y += dy[dir];
    next->visited = 1;
    r->visited = 1;
    return 1;
}

void maze_open(Maze *m, int dir)
{
    static const int dx[4] = { 0, 0, 1, -1 }, dy[4] = { -1, 1, 0, 0 };
    Room *r = maze_here(m);
    if (!r || dir > DIR_W) return;
    r->opened |= 1 << dir;
    Room *next = maze_at(m, m->x + dx[dir], m->y + dy[dir]);
    if (next) next->opened |= 1 << opposite(dir);
}

int maze_rooms(const Maze *m)
{
    int n = 0;
    for (int y = 0; y < MAZE_H; y++)
        for (int x = 0; x < MAZE_W; x++) n += m->rooms[y][x].exists;
    return n;
}

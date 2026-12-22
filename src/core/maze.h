#ifndef MM_MAZE_H
#define MM_MAZE_H
#include <stdint.h>

enum { MAZE_W = 10, MAZE_H = 10, MAZE_STEPS = 40, NONE = 40, NMATCHES = 5 };
enum { DIR_N, DIR_S, DIR_E, DIR_W, DIR_STAIRS };

typedef struct {
    int exists, visited;
    int wall, floor, ceiling, character;
    uint8_t doors, opened;
    uint64_t small, front;
} Room;

typedef struct {
    Room rooms[MAZE_H][MAZE_W];
    int x, y, sx, sy, ex, ey;
    int matches[NMATCHES];
    int lit;
} Maze;

void maze_generate(Maze *m);
void maze_redecorate(Maze *m);
Room *maze_here(Maze *m);
Room *maze_at(Maze *m, int x, int y);
int maze_has_door(const Room *r, int dir);
int maze_walk(Maze *m, int dir);
void maze_open(Maze *m, int dir);
int opposite(int dir);
int maze_rooms(const Maze *m);

#endif

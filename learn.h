#ifndef CHECKERS_LEARN_H
#define CHECKERS_LEARN_H

#include "board.h"

#define N_LESSONS 8
#define N_PUZZLES 7
#define REVIEW_MAX 5

enum {
  GOAL_ANY = 0,
  GOAL_CAPTURE,
  GOAL_MULTI,
  GOAL_CROWN,
  GOAL_KING_QUIET,
  GOAL_KING_CAPTURE,
  GOAL_FORK,
  GOAL_BLOCK,
  GOAL_LONGER
};

typedef struct {
  const char *title;
  const char *task;
  const char *hint;
  const char *fail;
  int goal;
  int nplace;
  unsigned char place[16][3]; /* r, c, piece */
} LearnItem;

typedef struct {
  int ply;
  char text[80];
} ReviewItem;

const LearnItem *learn_lesson(int i);
const LearnItem *learn_puzzle(int i);
void learn_load(Board *b, const LearnItem *it);

int learn_max_captures(const Board *b, int side);
int learn_success(const LearnItem *it, const Board *before, int side,
                  const Move *m, const Board *after);

void coach_after_move(const Board *before, int side, const Move *played,
                      const Board *after, char *out, int n);
void coach_hint_text(const Board *b, int side, const Move *m, char *out, int n);

int review_collect(const Board *start, int player_side,
                   const Move *log, int nlog,
                   ReviewItem *out, int max);

#endif

#ifndef CHECKERS_AI_H
#define CHECKERS_AI_H

#include "board.h"

enum {
  DIFF_EASY = 0,
  DIFF_MEDIUM = 1,
  DIFF_HARD = 2,
  DIFF_EXPERT = 3,
  N_DIFF = 4
};

const char *ai_diff_name(int diff);
int ai_diff_depth(int diff);
int ai_diff_jitter(int diff); /* 0..100 chance to play a weaker move */
int ai_diff_qdepth(int diff); /* capture quiescence plies */
int ai_score_mult(int diff);  /* score multiplier x1..x4 */

int ai_eval(const Board *b, int side);
int ai_choose(const Board *b, int side, int diff, int ply, unsigned *rng, Move *out);
int ai_last_nodes(void);

#endif

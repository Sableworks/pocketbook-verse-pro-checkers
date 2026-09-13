#include "ai.h"

#include <string.h>

#define INF 100000
#define NODE_CAP 90000

static int g_nodes;

static unsigned next_rng(unsigned *rng) {
  unsigned x = *rng;
  if (x == 0) x = 0xA341316Cu;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *rng = x;
  return x;
}

static int rng_n(unsigned *rng, int n) {
  if (n <= 1) return 0;
  return (int)(next_rng(rng) % (unsigned)n);
}

const char *ai_diff_name(int diff) {
  if (diff == DIFF_EASY) return "Easy";
  if (diff == DIFF_MEDIUM) return "Medium";
  if (diff == DIFF_HARD) return "Hard";
  if (diff == DIFF_EXPERT) return "Expert";
  return "Medium";
}

int ai_diff_depth(int diff) {
  if (diff == DIFF_EASY) return 2;
  if (diff == DIFF_MEDIUM) return 3;
  if (diff == DIFF_HARD) return 5;
  if (diff == DIFF_EXPERT) return 7;
  return 3;
}

int ai_diff_jitter(int diff) {
  if (diff == DIFF_EASY) return 45;
  if (diff == DIFF_MEDIUM) return 18;
  if (diff == DIFF_HARD) return 4;
  return 0;
}

int ai_score_mult(int diff) {
  if (diff == DIFF_EASY) return 1;
  if (diff == DIFF_MEDIUM) return 2;
  if (diff == DIFF_HARD) return 3;
  if (diff == DIFF_EXPERT) return 4;
  return 2;
}

static int center_bonus(int r, int c) {
  int dr = r < 3 ? r : 7 - r;
  int dc = c < 3 ? c : 7 - c;
  int d = dr < dc ? dr : dc;
  return d * 3;
}

int ai_eval(const Board *b, int side) {
  int r, c, s = 0, red_n = 0, blk_n = 0;
  Move buf[MAX_MOVES];
  int red_m, blk_m;

  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int p = b->sq[r][c];
      if (p == SQ_RED) {
        s += 100 + 10 * (7 - r) + center_bonus(r, c);
        if (r >= 6) s += 8; /* back rank */
        red_n++;
      } else if (p == SQ_RED_KING) {
        s += 175 + center_bonus(r, c) * 2;
        red_n++;
      } else if (p == SQ_BLACK) {
        s -= 100 + 10 * r + center_bonus(r, c);
        if (r <= 1) s -= 8;
        blk_n++;
      } else if (p == SQ_BLACK_KING) {
        s -= 175 + center_bonus(r, c) * 2;
        blk_n++;
      }
    }
  }

  if (red_n == 0) s -= 8000;
  if (blk_n == 0) s += 8000;

  red_m = board_generate(b, SIDE_RED, buf, MAX_MOVES);
  blk_m = board_generate(b, SIDE_BLACK, buf, MAX_MOVES);
  s += 4 * (red_m - blk_m);
  if (red_n == 0 || red_m == 0) s -= 4000;
  if (blk_n == 0 || blk_m == 0) s += 4000;

  return side == SIDE_RED ? s : -s;
}

static int negamax(const Board *b, int side, int depth, int alpha, int beta, int ply) {
  Move mv[MAX_MOVES];
  int n, i, best;
  if (++g_nodes > NODE_CAP) return ai_eval(b, side);
  n = board_generate(b, side, mv, MAX_MOVES);
  if (n == 0) return -9000 + ply;
  if (depth <= 0) return ai_eval(b, side);
  best = -INF;
  for (i = 0; i < n; i++) {
    Board nb;
    int v;
    board_copy(&nb, b);
    board_apply(&nb, &mv[i]);
    v = -negamax(&nb, 1 - side, depth - 1, -beta, -alpha, ply + 1);
    if (v > best) best = v;
    if (v > alpha) alpha = v;
    if (alpha >= beta) break;
    if (g_nodes > NODE_CAP) break;
  }
  return best;
}

static void score_moves(const Board *b, int side, int depth,
                        Move *mv, int n, int *score) {
  int i;
  g_nodes = 0;
  for (i = 0; i < n; i++) {
    Board nb;
    board_copy(&nb, b);
    board_apply(&nb, &mv[i]);
    score[i] = -negamax(&nb, 1 - side, depth - 1, -INF, INF, 1);
  }
}

int ai_choose(const Board *b, int side, int diff, unsigned *rng, Move *out) {
  Move mv[MAX_MOVES];
  int score[MAX_MOVES];
  int n, i, best, bi, depth, jitter;
  unsigned local = rng ? *rng : 1u;

  if (diff < 0 || diff >= N_DIFF) diff = DIFF_MEDIUM;
  n = board_generate(b, side, mv, MAX_MOVES);
  if (n <= 0) return 0;
  if (n == 1) {
    if (out) *out = mv[0];
    return 1;
  }

  depth = ai_diff_depth(diff);
  jitter = ai_diff_jitter(diff);
  score_moves(b, side, depth, mv, n, score);

  best = -INF;
  bi = 0;
  for (i = 0; i < n; i++) {
    if (score[i] > best) {
      best = score[i];
      bi = i;
    }
  }

  if (jitter > 0 && rng_n(&local, 100) < jitter) {
    int pool[MAX_MOVES];
    int pn = 0;
    int floor = best - (diff == DIFF_EASY ? 80 : 25);
    for (i = 0; i < n; i++) {
      if (score[i] >= floor) pool[pn++] = i;
    }
    if (pn > 0) bi = pool[rng_n(&local, pn)];
    else bi = rng_n(&local, n);
  }

  if (rng) *rng = local;
  if (out) *out = mv[bi];
  return 1;
}

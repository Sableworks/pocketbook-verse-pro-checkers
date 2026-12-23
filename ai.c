#include "ai.h"

#include <string.h>
#include <time.h>

#define INF 100000

static int g_nodes;
static int g_node_cap;
static int g_qmax;
static int g_use_mob;
static clock_t g_t0;
static int g_ms_cap;

static int search_halted(void) {
  if (g_nodes > g_node_cap) return 1;
  if (g_ms_cap > 0) {
    long ms = (long)((clock() - g_t0) * 1000 / CLOCKS_PER_SEC);
    if (ms >= g_ms_cap) return 1;
  }
  return 0;
}

static int ai_ms_cap(int diff) {
  if (diff <= DIFF_EASY) return 120;
  if (diff == DIFF_MEDIUM) return 280;
  if (diff == DIFF_HARD) return 800;
  return 1600;
}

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
  if (diff == DIFF_EASY) return 1;
  if (diff == DIFF_MEDIUM) return 3;
  if (diff == DIFF_HARD) return 5;
  if (diff == DIFF_EXPERT) return 7;
  return 3;
}

int ai_diff_jitter(int diff) {
  if (diff == DIFF_EASY) return 75;
  if (diff == DIFF_MEDIUM) return 22;
  if (diff == DIFF_HARD) return 5;
  return 0;
}

int ai_diff_qdepth(int diff) {
  if (diff <= DIFF_EASY) return 0;
  if (diff == DIFF_MEDIUM) return 2;
  if (diff == DIFF_HARD) return 4;
  return 6;
}

static int ai_node_cap(int diff) {
  if (diff <= DIFF_EASY) return 4000;
  if (diff == DIFF_MEDIUM) return 18000;
  if (diff == DIFF_HARD) return 70000;
  return 110000;
}

int ai_last_nodes(void) {
  return g_nodes;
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
        if (r >= 6) s += 8;
        red_n++;
      } else if (p == SQ_RED_KING) {
        s += 180 + center_bonus(r, c) * 2;
        red_n++;
      } else if (p == SQ_BLACK) {
        s -= 100 + 10 * r + center_bonus(r, c);
        if (r <= 1) s -= 8;
        blk_n++;
      } else if (p == SQ_BLACK_KING) {
        s -= 180 + center_bonus(r, c) * 2;
        blk_n++;
      }
    }
  }

  if (red_n == 0) s -= 8000;
  if (blk_n == 0) s += 8000;

  if (g_use_mob) {
    red_m = board_generate(b, SIDE_RED, buf, MAX_MOVES);
    blk_m = board_generate(b, SIDE_BLACK, buf, MAX_MOVES);
    s += 4 * (red_m - blk_m);
    if (red_n == 0 || red_m == 0) s -= 4000;
    if (blk_n == 0 || blk_m == 0) s += 4000;
  } else {
    if (red_n == 0) s -= 4000;
    if (blk_n == 0) s += 4000;
  }

  return side == SIDE_RED ? s : -s;
}

static void sort_captures_first(Move *mv, int n) {
  int i, j;
  for (i = 1; i < n; i++) {
    Move key = mv[i];
    j = i - 1;
    while (j >= 0 && mv[j].captures < key.captures) {
      mv[j + 1] = mv[j];
      j--;
    }
    mv[j + 1] = key;
  }
}

static int negamax(const Board *b, int side, int depth, int qply,
                   int alpha, int beta, int ply) {
  Move mv[MAX_MOVES];
  int n, i, best, in_q;
  if (++g_nodes > g_node_cap || search_halted()) return ai_eval(b, side);

  n = board_generate(b, side, mv, MAX_MOVES);
  if (n == 0) return -9000 + ply;

  in_q = (depth <= 0);
  if (in_q) {
    if (qply >= g_qmax || mv[0].captures == 0) return ai_eval(b, side);
  }

  sort_captures_first(mv, n);
  best = -INF;
  for (i = 0; i < n; i++) {
    Board nb;
    int v, nd, nq;
    if (in_q && mv[i].captures == 0) continue;
    board_copy(&nb, b);
    board_apply(&nb, &mv[i]);
    nd = in_q ? 0 : depth - 1;
    nq = in_q ? qply + 1 : 0;
    v = -negamax(&nb, 1 - side, nd, nq, -beta, -alpha, ply + 1);
    if (v > best) best = v;
    if (v > alpha) alpha = v;
    if (alpha >= beta) break;
    if (search_halted()) break;
  }
  if (best == -INF) return ai_eval(b, side);
  return best;
}

static void score_moves(const Board *b, int side, int depth,
                        Move *mv, int n, int *score) {
  int i;
  for (i = 0; i < n; i++) {
    Board nb;
    board_copy(&nb, b);
    board_apply(&nb, &mv[i]);
    if (search_halted()) {
      score[i] = ai_eval(&nb, side);
      continue;
    }
    score[i] = -negamax(&nb, 1 - side, depth - 1, 0, -INF, INF, 1);
  }
}

int ai_choose(const Board *b, int side, int diff, int ply, unsigned *rng, Move *out) {
  Move mv[MAX_MOVES];
  int score[MAX_MOVES];
  int n, i, best, bi, depth, jitter;
  unsigned local = rng ? *rng : 1u;

  (void)ply;
  if (diff < 0 || diff >= N_DIFF) diff = DIFF_MEDIUM;
  n = board_generate(b, side, mv, MAX_MOVES);
  if (n <= 0) return 0;
  if (n == 1) {
    g_nodes = 0;
    if (out) *out = mv[0];
    return 1;
  }

  depth = ai_diff_depth(diff);
  jitter = ai_diff_jitter(diff);
  g_qmax = ai_diff_qdepth(diff);
  g_use_mob = (diff >= DIFF_HARD);
  g_nodes = 0;
  g_node_cap = ai_node_cap(diff);
  g_ms_cap = ai_ms_cap(diff);
  g_t0 = clock();
  sort_captures_first(mv, n);

  best = -INF;
  bi = 0;
  {
    int d, completed = 0;
    int last_score[MAX_MOVES];
    for (d = 1; d <= depth; d++) {
      score_moves(b, side, d, mv, n, score);
      if (search_halted() && completed > 0) break;
      memcpy(last_score, score, sizeof(int) * (size_t)n);
      completed = d;
      best = -INF;
      bi = 0;
      for (i = 0; i < n; i++) {
        if (last_score[i] > best) {
          best = last_score[i];
          bi = i;
        }
      }
    }
    memcpy(score, last_score, sizeof(int) * (size_t)n);
  }

  if (jitter > 0 && rng_n(&local, 100) < jitter) {
    int pool[MAX_MOVES];
    int pn = 0;
    int floor;
    if (diff == DIFF_EASY) {
      /* Often any legal move — Easy should feel clearly weaker. */
      for (i = 0; i < n; i++) pool[pn++] = i;
    } else {
      floor = best - (diff == DIFF_MEDIUM ? 40 : 18);
      for (i = 0; i < n; i++) {
        if (score[i] >= floor) pool[pn++] = i;
      }
    }
    if (pn > 0) bi = pool[rng_n(&local, pn)];
  }

  if (rng) *rng = local;
  if (out) *out = mv[bi];
  return 1;
}

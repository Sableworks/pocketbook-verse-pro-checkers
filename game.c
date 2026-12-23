#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void keep_meta(Game *g, ScoreEntry scores[N_DIFF][N_SCORES], int score_n[N_DIFF],
                      int w[N_DIFF], int l[N_DIFF], int d[N_DIFF], int *seen,
                      int *coach, int *lessons, int *puzzles) {
  memcpy(scores, g->scores, sizeof(g->scores));
  memcpy(score_n, g->score_n, sizeof(g->score_n));
  memcpy(w, g->stat_w, sizeof(g->stat_w));
  memcpy(l, g->stat_l, sizeof(g->stat_l));
  memcpy(d, g->stat_d, sizeof(g->stat_d));
  if (seen) *seen = g->seen_tip;
  if (coach) *coach = g->coach_on;
  if (lessons) *lessons = g->lesson_bits;
  if (puzzles) *puzzles = g->puzzle_bits;
}

static void restore_meta(Game *g, ScoreEntry scores[N_DIFF][N_SCORES], int score_n[N_DIFF],
                         int w[N_DIFF], int l[N_DIFF], int d[N_DIFF], int seen,
                         int coach, int lessons, int puzzles) {
  memcpy(g->scores, scores, sizeof(g->scores));
  memcpy(g->score_n, score_n, sizeof(g->score_n));
  memcpy(g->stat_w, w, sizeof(g->stat_w));
  memcpy(g->stat_l, l, sizeof(g->stat_l));
  memcpy(g->stat_d, d, sizeof(g->stat_d));
  g->seen_tip = seen;
  g->coach_on = coach;
  g->lesson_bits = lessons;
  g->puzzle_bits = puzzles;
}

static void record_hash(Game *g) {
  unsigned h;
  if (!g) return;
  h = board_hash(&g->board, g->side);
  if (g->hash_n >= HASH_MAX) {
    memmove(&g->hashes[0], &g->hashes[1], sizeof(unsigned) * (HASH_MAX - 1));
    g->hash_n = HASH_MAX - 1;
  }
  g->hashes[g->hash_n++] = h;
}

static int hash_repeats(const Game *g) {
  int i, n = 0;
  unsigned h;
  if (!g || g->hash_n <= 0) return 0;
  h = g->hashes[g->hash_n - 1];
  for (i = 0; i < g->hash_n; i++) {
    if (g->hashes[i] == h) n++;
  }
  return n;
}

void game_init(Game *g, int mode, int difficulty, int player_side, unsigned seed) {
  ScoreEntry scores[N_DIFF][N_SCORES];
  int score_n[N_DIFF], w[N_DIFF], l[N_DIFF], d[N_DIFF];
  int seen = 0, coach = 1, lessons = 0, puzzles = 0;
  if (!g) return;
  keep_meta(g, scores, score_n, w, l, d, &seen, &coach, &lessons, &puzzles);
  memset(g, 0, sizeof(*g));
  restore_meta(g, scores, score_n, w, l, d, seen, coach, lessons, puzzles);

  if (mode != MODE_HOTSEAT && mode != MODE_LEARN) mode = MODE_AI;
  if (difficulty < 0 || difficulty >= N_DIFF) difficulty = DIFF_MEDIUM;
  if (player_side != SIDE_BLACK) player_side = SIDE_RED;

  g->mode = mode;
  g->difficulty = difficulty;
  g->player_side = player_side;
  g->side = SIDE_RED;
  g->status = ST_PLAYING;
  g->rng = seed ? seed : (unsigned)time(0);
  if (g->rng == 0) g->rng = 1;
  board_setup(&g->board);
  g->start_board = g->board;
  record_hash(g);
  game_push_hist(g);
}

void game_load_board(Game *g, const Board *b, int side) {
  if (!g || !b) return;
  g->board = *b;
  g->start_board = *b;
  g->side = (side == SIDE_BLACK) ? SIDE_BLACK : SIDE_RED;
  g->status = ST_PLAYING;
  g->ply = 0;
  g->idle_plies = 0;
  g->hist_n = 0;
  g->hash_n = 0;
  g->movelog_n = 0;
  g->last_note[0] = '\0';
  record_hash(g);
  game_push_hist(g);
}

void game_push_hist(Game *g) {
  HistFrame *f;
  if (!g) return;
  if (g->hist_n >= HIST_MAX) {
    memmove(&g->hist[0], &g->hist[1], sizeof(HistFrame) * (HIST_MAX - 1));
    g->hist_n = HIST_MAX - 1;
  }
  f = &g->hist[g->hist_n++];
  f->board = g->board;
  f->side = g->side;
  f->score = g->score;
  f->ply = g->ply;
  f->idle_plies = g->idle_plies;
  f->captures_red = g->captures_red;
  f->captures_black = g->captures_black;
  f->crowns_red = g->crowns_red;
  f->crowns_black = g->crowns_black;
  f->hints_used = g->hints_used;
  f->hash_n = g->hash_n;
}

static void restore_frame(Game *g, const HistFrame *f) {
  g->board = f->board;
  g->side = f->side;
  g->score = f->score;
  g->ply = f->ply;
  g->idle_plies = f->idle_plies;
  g->captures_red = f->captures_red;
  g->captures_black = f->captures_black;
  g->crowns_red = f->crowns_red;
  g->crowns_black = f->crowns_black;
  g->hints_used = f->hints_used;
  g->hash_n = f->hash_n;
  if (g->hash_n < 0) g->hash_n = 0;
  if (g->hash_n > HASH_MAX) g->hash_n = HASH_MAX;
}

int game_undo(Game *g, int vs_ai) {
  int steps = vs_ai ? 2 : 1;
  if (!g || g->status != ST_PLAYING) return 0;
  if (g->hist_n <= steps) return 0;
  g->hist_n -= steps;
  restore_frame(g, &g->hist[g->hist_n - 1]);
  if (g->movelog_n >= steps) g->movelog_n -= steps;
  else g->movelog_n = 0;
  g->undos_used++;
  if (g->mode == MODE_AI) {
    if (g->score >= 10) g->score -= 10;
    else g->score = 0;
  }
  g->last_award = 0;
  snprintf(g->last_note, sizeof(g->last_note), "Undo");
  return 1;
}

int game_legal(const Game *g, Move *out, int max) {
  if (!g) return 0;
  return board_generate(&g->board, g->side, out, max);
}

static void check_end(Game *g) {
  Move mv[MAX_MOVES];
  int n, red, black, rmen, rkg, bmen, bkg;
  if (g->status != ST_PLAYING) return;
  red = board_count_side(&g->board, SIDE_RED, &rmen, &rkg);
  black = board_count_side(&g->board, SIDE_BLACK, &bmen, &bkg);
  if (red == 0) {
    g->status = ST_WIN_BLACK;
    return;
  }
  if (black == 0) {
    g->status = ST_WIN_RED;
    return;
  }
  n = board_generate(&g->board, g->side, mv, MAX_MOVES);
  if (n == 0) {
    g->status = (g->side == SIDE_RED) ? ST_WIN_BLACK : ST_WIN_RED;
    return;
  }
  if (hash_repeats(g) >= 3) {
    g->status = ST_DRAW;
    return;
  }
  if (g->idle_plies >= IDLE_DRAW_PLIES) {
    g->status = ST_DRAW;
    return;
  }
  if (rmen == 0 && bmen == 0 && red + black <= 3 &&
      g->idle_plies >= LATE_DRAW_PLIES) {
    g->status = ST_DRAW;
  }
}

long game_award_move(Game *g, const Move *m, int crowned, int mover) {
  long pts = 0;
  int mult;
  if (!g || !m) return 0;
  if (g->mode != MODE_AI) return 0;
  if (mover != g->player_side) return 0;
  mult = ai_score_mult(g->difficulty);
  if (m->captures > 0) {
    int i;
    pts += 30L * m->captures;
    if (m->captures > 1) pts += 15L * (m->captures - 1);
    for (i = 0; i < m->captures; i++) {
      if (piece_is_king(m->cap_kind[i])) pts += 30;
    }
  }
  if (crowned) pts += 50;
  pts *= mult;
  g->score += pts;
  g->last_award = pts;
  return pts;
}

void game_charge_hint(Game *g) {
  if (!g || g->mode != MODE_AI) return;
  g->hints_used++;
  if (g->score >= 20) g->score -= 20;
  else g->score = 0;
}

int game_play(Game *g, const Move *m) {
  int crowned, mover;
  char who[8], mv[40];
  if (!g || !m || g->status != ST_PLAYING) return 0;
  if (!board_move_legal(&g->board, g->side, m)) return 0;
  mover = g->side;
  crowned = board_apply(&g->board, m);

  if (m->captures > 0) {
    if (mover == SIDE_RED) g->captures_red += m->captures;
    else g->captures_black += m->captures;
    g->idle_plies = 0;
  } else {
    g->idle_plies++;
  }
  if (crowned) {
    if (mover == SIDE_RED) g->crowns_red++;
    else g->crowns_black++;
    g->idle_plies = 0;
  }

  g->last_award = 0;
  game_award_move(g, m, crowned, mover);
  if (g->movelog_n < MOVELOG_MAX) g->movelog[g->movelog_n++] = *m;
  g->ply++;
  g->side = 1 - g->side;
  record_hash(g);
  move_format(m, mv, (int)sizeof(mv));
  snprintf(who, sizeof(who), "%s", mover == SIDE_RED ? "Red" : "Black");
  if (g->last_award > 0)
    snprintf(g->last_note, sizeof(g->last_note), "%s %s  +%ld", who, mv, g->last_award);
  else
    snprintf(g->last_note, sizeof(g->last_note), "%s %s", who, mv);
  check_end(g);
  if (g->status == ST_PLAYING) game_push_hist(g);
  else game_finish_score(g);
  return 1;
}

void game_finish_score(Game *g) {
  int men = 0, kings = 0, won;
  long bonus;
  int mult;
  if (!g) return;
  if (g->mode != MODE_AI) return;
  won = game_player_won(g);
  mult = ai_score_mult(g->difficulty);
  if (won) {
    board_count_side(&g->board, g->player_side, &men, &kings);
    bonus = 300 + 15L * men + 25L * kings;
    if (g->hints_used == 0) bonus += 40;
    if (g->undos_used == 0) bonus += 25;
    g->pts_bonus = bonus * mult;
    g->score += g->pts_bonus;
    g->stat_w[g->difficulty]++;
  } else if (g->status == ST_DRAW) {
    g->pts_bonus = 80L * mult;
    g->score += g->pts_bonus;
    g->stat_d[g->difficulty]++;
  } else {
    g->pts_bonus = 0;
    g->stat_l[g->difficulty]++;
  }
}

void game_add_highscore(Game *g, long when) {
  ScoreEntry e;
  int i, n, d;
  if (!g || g->mode != MODE_AI || g->score <= 0) return;
  d = g->difficulty;
  e.score = g->score;
  e.difficulty = d;
  e.moves = g->ply;
  e.when = when;
  n = g->score_n[d];
  for (i = 0; i < n; i++) {
    if (e.score > g->scores[d][i].score) break;
  }
  if (i >= N_SCORES) return;
  if (n < N_SCORES) n++;
  if (i < n - 1) {
    memmove(&g->scores[d][i + 1], &g->scores[d][i],
            sizeof(ScoreEntry) * (size_t)(n - 1 - i));
  }
  g->scores[d][i] = e;
  g->score_n[d] = n;
}

void game_clear_stats(Game *g) {
  if (!g) return;
  memset(g->scores, 0, sizeof(g->scores));
  memset(g->score_n, 0, sizeof(g->score_n));
  memset(g->stat_w, 0, sizeof(g->stat_w));
  memset(g->stat_l, 0, sizeof(g->stat_l));
  memset(g->stat_d, 0, sizeof(g->stat_d));
}

int game_over(const Game *g) {
  return g && g->status != ST_PLAYING;
}

int game_player_won(const Game *g) {
  if (!g) return 0;
  if (g->player_side == SIDE_RED) return g->status == ST_WIN_RED;
  return g->status == ST_WIN_BLACK;
}

int game_is_draw(const Game *g) {
  return g && g->status == ST_DRAW;
}

const char *game_mode_name(int mode) {
  return mode == MODE_HOTSEAT ? "Two players" : "vs Computer";
}

const char *game_status_text(const Game *g) {
  if (!g) return "";
  if (g->status == ST_DRAW) return "Draw";
  if (g->status == ST_WIN_RED) return "Red wins";
  if (g->status == ST_WIN_BLACK) return "Black wins";
  return g->side == SIDE_RED ? "Red to move" : "Black to move";
}

static void strip_nl(char *s) {
  size_t L = strlen(s);
  while (L > 0 && (s[L - 1] == '\n' || s[L - 1] == '\r')) s[--L] = '\0';
}

static int write_atomic(const char *path, int (*writer)(FILE *, const void *), const void *ctx) {
  char tmp[260];
  FILE *f;
  if (!path || !writer) return 0;
  if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return 0;
  f = fopen(tmp, "w");
  if (!f) return 0;
  if (!writer(f, ctx)) {
    fclose(f);
    remove(tmp);
    return 0;
  }
  if (fclose(f) != 0) {
    remove(tmp);
    return 0;
  }
  remove(path);
  if (rename(tmp, path) != 0) {
    remove(tmp);
    return 0;
  }
  return 1;
}

static void write_move_line(FILE *f, const char *key, int i, const Move *m) {
  int k;
  fprintf(f, "%s=%d,%d,%d,%d", key, i, m->len, m->captures, m->crowned);
  for (k = 0; k < m->len && k < MAX_PATH; k++)
    fprintf(f, ",%d,%d", m->r[k], m->c[k]);
  for (k = 0; k < m->captures && k < MAX_PATH; k++)
    fprintf(f, ",%d,%d,%d", m->cap_r[k], m->cap_c[k], m->cap_kind[k]);
  fprintf(f, "\n");
}

static int parse_move_line(const char *val, int *idx, Move *m) {
  const char *p = val;
  int k, n = 0;
  int nums[4 + MAX_PATH * 2 + (MAX_PATH - 1) * 3];
  memset(m, 0, sizeof(*m));
  while (*p && n < (int)(sizeof(nums) / sizeof(nums[0]))) {
    char *end = 0;
    nums[n++] = (int)strtol(p, &end, 10);
    if (end == p) break;
    p = end;
    if (*p == ',') p++;
  }
  if (n < 4) return 0;
  *idx = nums[0];
  m->len = nums[1];
  m->captures = nums[2];
  m->crowned = nums[3];
  if (m->len < 2 || m->len > MAX_PATH || m->captures < 0 || m->captures >= MAX_PATH)
    return 0;
  if (n < 4 + m->len * 2 + m->captures * 3) return 0;
  for (k = 0; k < m->len; k++) {
    m->r[k] = nums[4 + k * 2];
    m->c[k] = nums[5 + k * 2];
    if (!board_inb(m->r[k], m->c[k])) return 0;
  }
  for (k = 0; k < m->captures; k++) {
    int base = 4 + m->len * 2 + k * 3;
    m->cap_r[k] = nums[base];
    m->cap_c[k] = nums[base + 1];
    m->cap_kind[k] = nums[base + 2];
  }
  return 1;
}

static int write_save_file(FILE *f, const void *ctx) {
  const Game *g = (const Game *)ctx;
  int r, c, i;
  fprintf(f, "magic=CHK3\n");
  fprintf(f, "mode=%d\n", g->mode);
  fprintf(f, "diff=%d\n", g->difficulty);
  fprintf(f, "side=%d\n", g->side);
  fprintf(f, "status=%d\n", g->status);
  fprintf(f, "score=%ld\n", g->score);
  fprintf(f, "ply=%d\n", g->ply);
  fprintf(f, "idle=%d\n", g->idle_plies);
  fprintf(f, "capr=%d\n", g->captures_red);
  fprintf(f, "capb=%d\n", g->captures_black);
  fprintf(f, "crnr=%d\n", g->crowns_red);
  fprintf(f, "crnb=%d\n", g->crowns_black);
  fprintf(f, "hints=%d\n", g->hints_used);
  fprintf(f, "undos=%d\n", g->undos_used);
  fprintf(f, "pside=%d\n", g->player_side);
  fprintf(f, "rng=%u\n", g->rng);
  fprintf(f, "hashn=%d\n", g->hash_n);
  for (i = 0; i < g->hash_n && i < HASH_MAX; i++)
    fprintf(f, "hsh=%d,%u\n", i, g->hashes[i]);
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      fprintf(f, "s%d%d=%u\n", r, c, (unsigned)g->board.sq[r][c]);
    }
  }
  fprintf(f, "hist=%d\n", g->hist_n);
  for (i = 0; i < g->hist_n && i < HIST_MAX; i++) {
    const HistFrame *hf = &g->hist[i];
    fprintf(f, "hf=%d,%d,%ld,%d,%d,%d,%d,%d,%d,%d,%d\n",
            i, hf->side, hf->score, hf->ply, hf->idle_plies,
            hf->captures_red, hf->captures_black,
            hf->crowns_red, hf->crowns_black, hf->hints_used, hf->hash_n);
    for (r = 0; r < BOARD_N; r++) {
      for (c = 0; c < BOARD_N; c++) {
        fprintf(f, "hb=%d,%d,%d,%u\n", i, r, c, (unsigned)hf->board.sq[r][c]);
      }
    }
  }
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      fprintf(f, "t%d%d=%u\n", r, c, (unsigned)g->start_board.sq[r][c]);
    }
  }
  fprintf(f, "mln=%d\n", g->movelog_n);
  for (i = 0; i < g->movelog_n && i < MOVELOG_MAX; i++)
    write_move_line(f, "ml", i, &g->movelog[i]);
  return 1;
}

int game_save(const Game *g, const char *path) {
  if (!g || !path) return 0;
  return write_atomic(path, write_save_file, g);
}

int game_load(Game *g, const char *path) {
  FILE *f;
  char line[512];
  int got = 0;
  ScoreEntry scores[N_DIFF][N_SCORES];
  int score_n[N_DIFF], w[N_DIFF], l[N_DIFF], d[N_DIFF];
  int seen = 0, coach = 1, lessons = 0, puzzles = 0;
  if (!g || !path) return 0;
  f = fopen(path, "r");
  if (!f) return 0;
  keep_meta(g, scores, score_n, w, l, d, &seen, &coach, &lessons, &puzzles);
  memset(g, 0, sizeof(*g));
  restore_meta(g, scores, score_n, w, l, d, seen, coach, lessons, puzzles);
  g->player_side = SIDE_RED;
  g->difficulty = DIFF_MEDIUM;
  while (fgets(line, sizeof(line), f)) {
    char *eq = strchr(line, '=');
    char *val;
    if (!eq) continue;
    *eq = '\0';
    val = eq + 1;
    strip_nl(val);
    if (strcmp(line, "magic") == 0)
      got = (strcmp(val, "CHK3") == 0 || strcmp(val, "CHK2") == 0 ||
             strcmp(val, "CHK1") == 0);
    else if (strcmp(line, "mode") == 0) g->mode = atoi(val);
    else if (strcmp(line, "diff") == 0) g->difficulty = atoi(val);
    else if (strcmp(line, "side") == 0) g->side = atoi(val);
    else if (strcmp(line, "status") == 0) g->status = atoi(val);
    else if (strcmp(line, "score") == 0) g->score = atol(val);
    else if (strcmp(line, "ply") == 0) g->ply = atoi(val);
    else if (strcmp(line, "idle") == 0) g->idle_plies = atoi(val);
    else if (strcmp(line, "capr") == 0) g->captures_red = atoi(val);
    else if (strcmp(line, "capb") == 0) g->captures_black = atoi(val);
    else if (strcmp(line, "crnr") == 0) g->crowns_red = atoi(val);
    else if (strcmp(line, "crnb") == 0) g->crowns_black = atoi(val);
    else if (strcmp(line, "hints") == 0) g->hints_used = atoi(val);
    else if (strcmp(line, "undos") == 0) g->undos_used = atoi(val);
    else if (strcmp(line, "pside") == 0) g->player_side = atoi(val);
    else if (strcmp(line, "rng") == 0) g->rng = (unsigned)strtoul(val, 0, 10);
    else if (strcmp(line, "hashn") == 0) {
      g->hash_n = atoi(val);
      if (g->hash_n < 0) g->hash_n = 0;
      if (g->hash_n > HASH_MAX) g->hash_n = HASH_MAX;
    } else if (strcmp(line, "hsh") == 0) {
      int i = 0;
      unsigned hv = 0;
      if (sscanf(val, "%d,%u", &i, &hv) == 2 && i >= 0 && i < HASH_MAX)
        g->hashes[i] = hv;
    } else if (strcmp(line, "hist") == 0) {
      g->hist_n = atoi(val);
      if (g->hist_n < 0) g->hist_n = 0;
      if (g->hist_n > HIST_MAX) g->hist_n = HIST_MAX;
    } else if (line[0] == 's' && strlen(line) == 3 && line[1] >= '0' && line[1] <= '7') {
      int r = line[1] - '0', c = line[2] - '0';
      if (r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N) {
        int v = atoi(val);
        if (v < 0 || v > SQ_BLACK_KING) v = SQ_EMPTY;
        g->board.sq[r][c] = (unsigned char)v;
      }
    } else if (line[0] == 't' && strlen(line) == 3 && line[1] >= '0' && line[1] <= '7') {
      int r = line[1] - '0', c = line[2] - '0';
      if (r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N) {
        int v = atoi(val);
        if (v < 0 || v > SQ_BLACK_KING) v = SQ_EMPTY;
        g->start_board.sq[r][c] = (unsigned char)v;
      }
    } else if (strcmp(line, "mln") == 0) {
      g->movelog_n = atoi(val);
      if (g->movelog_n < 0) g->movelog_n = 0;
      if (g->movelog_n > MOVELOG_MAX) g->movelog_n = MOVELOG_MAX;
    } else if (strcmp(line, "ml") == 0) {
      int i = 0;
      Move parsed;
      if (parse_move_line(val, &i, &parsed) && i >= 0 && i < MOVELOG_MAX)
        g->movelog[i] = parsed;
    } else if (strcmp(line, "hf") == 0) {
      int i = 0, sd = 0, ply = 0, idle = 0, cr = 0, cb = 0, kr = 0, kb = 0, hn = 0, hsn = 0;
      long sc = 0;
      if (sscanf(val, "%d,%d,%ld,%d,%d,%d,%d,%d,%d,%d,%d",
                 &i, &sd, &sc, &ply, &idle, &cr, &cb, &kr, &kb, &hn, &hsn) >= 3 &&
          i >= 0 && i < HIST_MAX) {
        g->hist[i].side = sd;
        g->hist[i].score = sc;
        g->hist[i].ply = ply;
        g->hist[i].idle_plies = idle;
        g->hist[i].captures_red = cr;
        g->hist[i].captures_black = cb;
        g->hist[i].crowns_red = kr;
        g->hist[i].crowns_black = kb;
        g->hist[i].hints_used = hn;
        g->hist[i].hash_n = hsn;
      }
    } else if (strcmp(line, "hb") == 0) {
      int i = 0, r = 0, c = 0;
      unsigned v = 0;
      if (sscanf(val, "%d,%d,%d,%u", &i, &r, &c, &v) == 4 &&
          i >= 0 && i < HIST_MAX && r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N) {
        if (v > SQ_BLACK_KING) v = SQ_EMPTY;
        g->hist[i].board.sq[r][c] = (unsigned char)v;
      }
    }
  }
  fclose(f);
  if (!got) return 0;
  if (g->mode != MODE_HOTSEAT && g->mode != MODE_LEARN) g->mode = MODE_AI;
  if (g->difficulty < 0 || g->difficulty >= N_DIFF) g->difficulty = DIFF_MEDIUM;
  if (g->side != SIDE_BLACK) g->side = SIDE_RED;
  if (g->player_side != SIDE_BLACK) g->player_side = SIDE_RED;
  if (g->hist_n <= 0) {
    if (g->hash_n <= 0) record_hash(g);
    game_push_hist(g);
  }
  if (g->hash_n <= 0) record_hash(g);
  {
    int empty = 1, rr, cc;
    for (rr = 0; rr < BOARD_N && empty; rr++)
      for (cc = 0; cc < BOARD_N; cc++)
        if (g->start_board.sq[rr][cc] != SQ_EMPTY) empty = 0;
    if (empty) board_setup(&g->start_board);
  }
  return 1;
}

static int write_meta_file(FILE *f, const void *ctx) {
  const Game *g = (const Game *)ctx;
  int d, i;
  fprintf(f, "magic=CHKM1\n");
  fprintf(f, "lastdiff=%d\n", g->difficulty);
  fprintf(f, "lastside=%d\n", g->player_side);
  fprintf(f, "seen=%d\n", g->seen_tip);
  fprintf(f, "coach=%d\n", g->coach_on);
  fprintf(f, "lessons=%d\n", g->lesson_bits);
  fprintf(f, "puzzles=%d\n", g->puzzle_bits);
  for (d = 0; d < N_DIFF; d++) {
    fprintf(f, "n%d=%d\n", d, g->score_n[d]);
    fprintf(f, "w%d=%d\n", d, g->stat_w[d]);
    fprintf(f, "l%d=%d\n", d, g->stat_l[d]);
    fprintf(f, "d%d=%d\n", d, g->stat_d[d]);
    for (i = 0; i < g->score_n[d] && i < N_SCORES; i++) {
      fprintf(f, "e%d%d=%ld,%d,%ld\n", d, i,
              g->scores[d][i].score,
              g->scores[d][i].moves,
              g->scores[d][i].when);
    }
  }
  return 1;
}

int game_save_meta(const Game *g, const char *path) {
  if (!g || !path) return 0;
  return write_atomic(path, write_meta_file, g);
}

int game_load_meta(Game *g, const char *path) {
  FILE *f;
  char line[160];
  int ok = 0;
  if (!g || !path) return 0;
  f = fopen(path, "r");
  if (!f) return 0;
  memset(g->scores, 0, sizeof(g->scores));
  memset(g->score_n, 0, sizeof(g->score_n));
  memset(g->stat_w, 0, sizeof(g->stat_w));
  memset(g->stat_l, 0, sizeof(g->stat_l));
  memset(g->stat_d, 0, sizeof(g->stat_d));
  g->coach_on = 1;
  while (fgets(line, sizeof(line), f)) {
    char *eq = strchr(line, '=');
    char *val;
    if (!eq) continue;
    *eq = '\0';
    val = eq + 1;
    strip_nl(val);
    if (strcmp(line, "magic") == 0) ok = (strcmp(val, "CHKM1") == 0);
    else if (strcmp(line, "lastdiff") == 0) {
      int df = atoi(val);
      if (df >= 0 && df < N_DIFF) g->difficulty = df;
    } else if (strcmp(line, "lastside") == 0) {
      g->player_side = (atoi(val) == SIDE_BLACK) ? SIDE_BLACK : SIDE_RED;
    } else if (strcmp(line, "seen") == 0) g->seen_tip = atoi(val) ? 1 : 0;
    else if (strcmp(line, "coach") == 0) g->coach_on = atoi(val) ? 1 : 0;
    else if (strcmp(line, "lessons") == 0) g->lesson_bits = atoi(val);
    else if (strcmp(line, "puzzles") == 0) g->puzzle_bits = atoi(val);
    else if (line[0] == 'n' && line[1] >= '0' && line[1] < '0' + N_DIFF) {
      int d = line[1] - '0';
      g->score_n[d] = atoi(val);
      if (g->score_n[d] > N_SCORES) g->score_n[d] = N_SCORES;
      if (g->score_n[d] < 0) g->score_n[d] = 0;
    } else if (line[0] == 'w' && line[1] >= '0' && line[1] < '0' + N_DIFF)
      g->stat_w[line[1] - '0'] = atoi(val);
    else if (line[0] == 'l' && line[1] >= '0' && line[1] < '0' + N_DIFF)
      g->stat_l[line[1] - '0'] = atoi(val);
    else if (line[0] == 'd' && line[1] >= '0' && line[1] < '0' + N_DIFF)
      g->stat_d[line[1] - '0'] = atoi(val);
    else if (line[0] == 'e' && strlen(line) >= 3) {
      int d = line[1] - '0';
      int i = line[2] - '0';
      long sc = 0, when = 0;
      int mv = 0;
      if (d >= 0 && d < N_DIFF && i >= 0 && i < N_SCORES &&
          sscanf(val, "%ld,%d,%ld", &sc, &mv, &when) == 3) {
        g->scores[d][i].score = sc;
        g->scores[d][i].moves = mv;
        g->scores[d][i].when = when;
        g->scores[d][i].difficulty = d;
      }
    }
  }
  fclose(f);
  return ok;
}

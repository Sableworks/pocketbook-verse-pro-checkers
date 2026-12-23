#ifndef CHECKERS_GAME_H
#define CHECKERS_GAME_H

#include "ai.h"
#include "board.h"

#define N_SCORES 10
#define HIST_MAX 32
#define HASH_MAX 128
#define IDLE_DRAW_PLIES 80
#define LATE_DRAW_PLIES 16

enum {
  MODE_AI = 0,
  MODE_HOTSEAT = 1,
  MODE_LEARN = 2
};

#define MOVELOG_MAX 256

enum {
  ST_PLAYING = 0,
  ST_WIN_RED = 1,
  ST_WIN_BLACK = 2,
  ST_DRAW = 3
};

typedef struct {
  long score;
  int difficulty;
  int moves;
  long when;
} ScoreEntry;

typedef struct {
  Board board;
  int side;
  long score;
  int ply;
  int idle_plies;
  int captures_red;
  int captures_black;
  int crowns_red;
  int crowns_black;
  int hints_used;
  int hash_n;
} HistFrame;

typedef struct {
  Board board;
  int side;
  int mode;
  int difficulty;
  int status;
  long score;
  int ply;
  int idle_plies;
  int captures_red;
  int captures_black;
  int crowns_red;
  int crowns_black;
  int hints_used;
  int undos_used;
  int player_side;
  unsigned rng;
  long last_award;
  long pts_bonus;
  char last_note[48];
  int seen_tip;
  int coach_on;
  int lesson_bits;
  int puzzle_bits;
  Move movelog[MOVELOG_MAX];
  int movelog_n;
  Board start_board;
  HistFrame hist[HIST_MAX];
  int hist_n;
  unsigned hashes[HASH_MAX];
  int hash_n;
  ScoreEntry scores[N_DIFF][N_SCORES];
  int score_n[N_DIFF];
  int stat_w[N_DIFF];
  int stat_l[N_DIFF];
  int stat_d[N_DIFF];
} Game;

void game_init(Game *g, int mode, int difficulty, int player_side, unsigned seed);
void game_load_board(Game *g, const Board *b, int side);
void game_push_hist(Game *g);
int game_undo(Game *g, int vs_ai);

int game_legal(const Game *g, Move *out, int max);
int game_play(Game *g, const Move *m);
int game_over(const Game *g);

long game_award_move(Game *g, const Move *m, int crowned, int mover);
void game_charge_hint(Game *g);
void game_finish_score(Game *g);
void game_add_highscore(Game *g, long when);
void game_clear_stats(Game *g);

int game_player_won(const Game *g);
int game_is_draw(const Game *g);

const char *game_mode_name(int mode);
const char *game_status_text(const Game *g);

int game_save(const Game *g, const char *path);
int game_load(Game *g, const char *path);
int game_save_meta(const Game *g, const char *path);
int game_load_meta(Game *g, const char *path);

#endif

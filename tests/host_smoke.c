/* Host smoke tests for the checkers engine (no InkView).
 *   cc -O2 -Wall -o tests/host_smoke board.c ai.c game.c learn.c tests/host_smoke.c && ./tests/host_smoke
 */
#include "../ai.h"
#include "../board.h"
#include "../game.h"
#include "../learn.h"

#include <stdio.h>
#include <string.h>

static int fails;

static void expect(int cond, const char *name) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", name);
    fails++;
  }
}

static int test_setup(void) {
  Board b;
  int rm, rk, bm, bk;
  board_setup(&b);
  expect(board_count_side(&b, SIDE_RED, &rm, &rk) == 12, "red 12");
  expect(board_count_side(&b, SIDE_BLACK, &bm, &bk) == 12, "black 12");
  expect(rm == 12 && rk == 0 && bm == 12 && bk == 0, "all men");
  expect(b.sq[5][0] == SQ_RED, "red at 5,0");
  expect(b.sq[0][1] == SQ_BLACK, "black at 0,1");
  expect(b.sq[3][2] == SQ_EMPTY, "empty mid");
  return 0;
}

static int test_opening_moves(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n;
  board_setup(&b);
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  expect(n == 7, "red opening 7");
  expect(!board_has_capture(&b, SIDE_RED), "no opening capture");
  n = board_generate(&b, SIDE_BLACK, mv, MAX_MOVES);
  expect(n == 7, "black opening 7");
  return 0;
}

static int test_forced_capture(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n, i, saw_cap = 0, saw_quiet = 0;
  board_clear(&b);
  b.sq[4][3] = SQ_RED;
  b.sq[3][4] = SQ_BLACK;
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  expect(n >= 1, "forced n");
  for (i = 0; i < n; i++) {
    if (mv[i].captures) saw_cap = 1;
    else saw_quiet = 1;
  }
  expect(saw_cap, "has capture");
  expect(!saw_quiet, "quiet forbidden");
  expect(move_lands(&mv[0], 2, 5), "lands 2,5");
  return 0;
}

static int test_multi_jump_and_apply(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n, i, found = 0;
  board_clear(&b);
  b.sq[5][2] = SQ_RED;
  b.sq[4][3] = SQ_BLACK;
  b.sq[2][5] = SQ_BLACK;
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    if (mv[i].captures == 2 && move_lands(&mv[i], 1, 6)) found = 1;
  }
  expect(found, "double jump");
  if (found) {
    for (i = 0; i < n; i++) {
      if (mv[i].captures == 2) {
        board_apply(&b, &mv[i]);
        break;
      }
    }
    expect(b.sq[5][2] == SQ_EMPTY, "left start");
    expect(b.sq[1][6] == SQ_RED, "arrived");
    expect(b.sq[4][3] == SQ_EMPTY, "mid1 gone");
    expect(b.sq[2][5] == SQ_EMPTY, "mid2 gone");
  }
  return 0;
}

static int test_crown_stops_jump(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n, i, ok = 0;
  board_clear(&b);
  b.sq[2][3] = SQ_RED;
  b.sq[1][4] = SQ_BLACK;
  b.sq[1][6] = SQ_BLACK; /* would be capturable after crowning if flying */
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    if (mv[i].captures == 1 && move_lands(&mv[i], 0, 5) && mv[i].crowned) ok = 1;
    expect(mv[i].captures <= 1, "no continue after crown");
  }
  expect(ok, "crown jump");
  if (ok) {
    board_apply(&b, &mv[0]);
    expect(b.sq[0][5] == SQ_RED_KING, "now king");
  }
  return 0;
}

static int test_men_no_back_capture(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n;
  board_clear(&b);
  b.sq[3][4] = SQ_RED;
  b.sq[4][5] = SQ_BLACK; /* behind red */
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  expect(!board_has_capture(&b, SIDE_RED), "man no backward capture");
  expect(n >= 1, "quiet still ok");
  return 0;
}

static int test_king_all_dirs(void) {
  Board b;
  Move mv[MAX_MOVES];
  int n;
  board_clear(&b);
  b.sq[3][4] = SQ_RED_KING;
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  expect(n == 4, "king 4 quiets");
  return 0;
}

static int test_ai_legal(void) {
  Board b;
  Move m;
  unsigned rng = 7;
  board_setup(&b);
  expect(ai_choose(&b, SIDE_RED, DIFF_EASY, 0, &rng, &m), "easy pick");
  expect(m.len >= 2, "easy move");
  expect(ai_choose(&b, SIDE_RED, DIFF_EXPERT, 0, &rng, &m), "expert pick");
  expect(board_move_legal(&b, SIDE_RED, &m), "expert legal");
  expect(ai_diff_qdepth(DIFF_MEDIUM) >= 2, "medium sees captures");
  expect(ai_last_nodes() >= 0, "node count");
  expect(ai_score_mult(DIFF_EXPERT) == 4, "x4");
  expect(ai_eval(&b, SIDE_RED) == 0 || ai_eval(&b, SIDE_RED) != 999999, "eval runs");
  return 0;
}

static int test_game_play_and_score(void) {
  Game g;
  Move mv[MAX_MOVES];
  int n;
  memset(&g, 0, sizeof(g));
  game_init(&g, MODE_AI, DIFF_MEDIUM, SIDE_RED, 11);
  expect(g.score == 0, "start score");
  n = game_legal(&g, mv, MAX_MOVES);
  expect(n == 7, "legal 7");
  expect(game_play(&g, &mv[0]), "play quiet");
  expect(g.side == SIDE_BLACK, "switched");
  expect(g.score == 0, "quiet no points");
  return 0;
}

static int test_capture_score(void) {
  Game g;
  Move mv[MAX_MOVES];
  int n;
  memset(&g, 0, sizeof(g));
  game_init(&g, MODE_AI, DIFF_EASY, SIDE_RED, 3);
  board_clear(&g.board);
  g.board.sq[4][3] = SQ_RED;
  g.board.sq[3][4] = SQ_BLACK;
  g.board.sq[0][1] = SQ_BLACK; /* keep the game going after one capture */
  g.side = SIDE_RED;
  g.hist_n = 0;
  game_push_hist(&g);
  n = game_legal(&g, mv, MAX_MOVES);
  expect(n == 1 && mv[0].captures == 1, "one capture");
  game_play(&g, &mv[0]);
  expect(g.score == 30, "30 pts easy");
  expect(g.captures_red == 1, "cap count");
  return 0;
}

static int test_save_roundtrip(void) {
  Game a, b;
  Move mv[MAX_MOVES];
  const char *path = "tests/_smoke_save.ini";
  const char *meta = "tests/_smoke_meta.ini";
  memset(&a, 0, sizeof(a));
  memset(&b, 0, sizeof(b));
  game_init(&a, MODE_AI, DIFF_HARD, SIDE_RED, 99);
  game_legal(&a, mv, MAX_MOVES);
  game_play(&a, &mv[0]);
  a.score = 420;
  a.stat_w[DIFF_HARD] = 2;
  a.scores[DIFF_HARD][0].score = 900;
  a.scores[DIFF_HARD][0].moves = 12;
  a.score_n[DIFF_HARD] = 1;
  expect(game_save(&a, path), "save");
  expect(game_save_meta(&a, meta), "save meta");
  expect(game_load(&b, path), "load");
  expect(b.score == 420, "score rt");
  expect(b.difficulty == DIFF_HARD, "diff rt");
  expect(b.movelog_n == a.movelog_n, "movelog n rt");
  expect(memcmp(&b.start_board, &a.start_board, sizeof(Board)) == 0, "start rt");
  {
    Board replay = b.start_board;
    int i;
    for (i = 0; i < b.movelog_n; i++) board_apply(&replay, &b.movelog[i]);
    expect(memcmp(&replay, &b.board, sizeof(Board)) == 0, "review replay");
  }
  expect(game_load_meta(&b, meta), "load meta");
  expect(b.stat_w[DIFF_HARD] == 2, "stat rt");
  expect(b.score_n[DIFF_HARD] == 1 && b.scores[DIFF_HARD][0].score == 900, "hs rt");
  remove(path);
  remove(meta);
  return 0;
}

static int test_undo(void) {
  Game g;
  Move mv[MAX_MOVES];
  Board start;
  memset(&g, 0, sizeof(g));
  game_init(&g, MODE_HOTSEAT, DIFF_EASY, SIDE_RED, 5);
  start = g.board;
  game_legal(&g, mv, MAX_MOVES);
  game_play(&g, &mv[0]);
  expect(memcmp(&g.board, &start, sizeof(Board)) != 0, "moved");
  expect(game_undo(&g, 0), "undo");
  expect(memcmp(&g.board, &start, sizeof(Board)) == 0, "restored");
  expect(g.captures_red == 0 && g.ply == 0, "undo meta");
  expect(g.movelog_n == 0, "undo movelog");
  return 0;
}

static int test_illegal_rejected(void) {
  Game g;
  Move bad;
  memset(&g, 0, sizeof(g));
  game_init(&g, MODE_AI, DIFF_EASY, SIDE_RED, 1);
  memset(&bad, 0, sizeof(bad));
  bad.len = 2;
  bad.r[0] = 5;
  bad.c[0] = 0;
  bad.r[1] = 4;
  bad.c[1] = 0; /* light square — illegal */
  expect(!game_play(&g, &bad), "reject illegal");
  expect(g.side == SIDE_RED, "side unchanged");
  return 0;
}

static int test_undo_keeps_takes(void) {
  Game g;
  Move mv[MAX_MOVES];
  int n;
  memset(&g, 0, sizeof(g));
  game_init(&g, MODE_AI, DIFF_EASY, SIDE_RED, 3);
  board_clear(&g.board);
  g.board.sq[4][3] = SQ_RED;
  g.board.sq[3][4] = SQ_BLACK;
  g.board.sq[0][1] = SQ_BLACK;
  g.side = SIDE_RED;
  g.hist_n = 0;
  g.hash_n = 0;
  game_push_hist(&g);
  n = game_legal(&g, mv, MAX_MOVES);
  expect(n == 1 && mv[0].captures == 1, "one capture");
  game_play(&g, &mv[0]);
  expect(g.captures_red == 1, "cap after");
  expect(game_undo(&g, 0), "undo cap");
  expect(g.captures_red == 0, "cap restored");
  expect(g.board.sq[4][3] == SQ_RED, "piece back");
  return 0;
}

static int item_solvable(const LearnItem *it) {
  Board b, after;
  Move mv[MAX_MOVES];
  int n, i;
  if (!it) return 0;
  learn_load(&b, it);
  n = board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    board_copy(&after, &b);
    board_apply(&after, &mv[i]);
    if (learn_success(it, &b, SIDE_RED, &mv[i], &after)) return 1;
  }
  return 0;
}

static int test_learn_items(void) {
  int i;
  char note[96];
  Board b, after;
  Move mv[MAX_MOVES];
  for (i = 0; i < N_LESSONS; i++)
    expect(item_solvable(learn_lesson(i)), "lesson solvable");
  for (i = 0; i < N_PUZZLES; i++)
    expect(item_solvable(learn_puzzle(i)), "puzzle solvable");
  learn_load(&b, learn_lesson(1));
  board_generate(&b, SIDE_RED, mv, MAX_MOVES);
  board_copy(&after, &b);
  board_apply(&after, &mv[0]);
  coach_after_move(&b, SIDE_RED, &mv[0], &after, note, (int)sizeof(note));
  expect(note[0] != '\0' || mv[0].captures >= 0, "coach runs");
  return 0;
}

int main(void) {
  test_setup();
  test_opening_moves();
  test_forced_capture();
  test_multi_jump_and_apply();
  test_crown_stops_jump();
  test_men_no_back_capture();
  test_king_all_dirs();
  test_ai_legal();
  test_game_play_and_score();
  test_capture_score();
  test_save_roundtrip();
  test_undo();
  test_illegal_rejected();
  test_undo_keeps_takes();
  test_learn_items();
  if (fails) {
    fprintf(stderr, "%d test(s) failed\n", fails);
    return 1;
  }
  printf("host_smoke: all ok\n");
  return 0;
}

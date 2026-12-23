#ifndef CHECKERS_BOARD_H
#define CHECKERS_BOARD_H

#define BOARD_N 8
#define MAX_MOVES 80
#define MAX_PATH 16

enum {
  SIDE_RED = 0,
  SIDE_BLACK = 1
};

enum {
  SQ_EMPTY = 0,
  SQ_RED = 1,
  SQ_RED_KING = 2,
  SQ_BLACK = 3,
  SQ_BLACK_KING = 4
};

typedef struct {
  int r[MAX_PATH];
  int c[MAX_PATH];
  int len; /* start square + landings */
  int cap_r[MAX_PATH];
  int cap_c[MAX_PATH];
  int cap_kind[MAX_PATH];
  int captures;
  int crowned;
} Move;

typedef struct {
  unsigned char sq[BOARD_N][BOARD_N];
} Board;

int board_inb(int r, int c);
int board_dark(int r, int c);
int piece_side(int p);
int piece_is_king(int p);
int piece_is_man(int p);
int piece_alive(int p);
int piece_enemy(int p, int side);

void board_clear(Board *b);
void board_setup(Board *b);
int board_copy(Board *dst, const Board *src);

int board_count_side(const Board *b, int side, int *men, int *kings);
int board_material(const Board *b, int side);

/* English / American checkers: mandatory capture, no flying kings,
 * men capture forward only, crowning ends a jump. */
int board_generate(const Board *b, int side, Move *out, int max);
int board_has_capture(const Board *b, int side);
int board_apply(Board *b, const Move *m); /* 1 if this move crowned */
int board_move_legal(const Board *b, int side, const Move *m);
unsigned board_hash(const Board *b, int side);

int move_equal(const Move *a, const Move *b);
int move_starts(const Move *m, int r, int c);
int move_lands(const Move *m, int r, int c); /* final square */
int move_next_from(const Move *m, int from_r, int from_c, int *nr, int *nc);
int move_square_at(const Move *m, int i, int *r, int *c);
void square_name(int r, int c, char out[3]);
void move_format(const Move *m, char *buf, int n);

#endif

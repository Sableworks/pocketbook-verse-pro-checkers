#include "board.h"

#include <stdio.h>
#include <string.h>

static const int DR[4] = {-1, -1, 1, 1};
static const int DC[4] = {-1, 1, -1, 1};

int board_inb(int r, int c) {
  return r >= 0 && r < BOARD_N && c >= 0 && c < BOARD_N;
}

int board_dark(int r, int c) {
  return ((r + c) & 1) == 1;
}

int piece_side(int p) {
  if (p == SQ_RED || p == SQ_RED_KING) return SIDE_RED;
  if (p == SQ_BLACK || p == SQ_BLACK_KING) return SIDE_BLACK;
  return -1;
}

int piece_is_king(int p) {
  return p == SQ_RED_KING || p == SQ_BLACK_KING;
}

int piece_is_man(int p) {
  return p == SQ_RED || p == SQ_BLACK;
}

int piece_alive(int p) {
  return p != SQ_EMPTY;
}

int piece_enemy(int p, int side) {
  int s = piece_side(p);
  return s >= 0 && s != side;
}

void board_clear(Board *b) {
  memset(b, 0, sizeof(*b));
}

void board_setup(Board *b) {
  int r, c;
  board_clear(b);
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      if (!board_dark(r, c)) continue;
      if (r <= 2) b->sq[r][c] = SQ_BLACK;
      else if (r >= 5) b->sq[r][c] = SQ_RED;
    }
  }
}

int board_copy(Board *dst, const Board *src) {
  if (!dst || !src) return 0;
  memcpy(dst, src, sizeof(*dst));
  return 1;
}

int board_count_side(const Board *b, int side, int *men, int *kings) {
  int r, c, m = 0, k = 0;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int p = b->sq[r][c];
      if (piece_side(p) != side) continue;
      if (piece_is_king(p)) k++;
      else m++;
    }
  }
  if (men) *men = m;
  if (kings) *kings = k;
  return m + k;
}

int board_material(const Board *b, int side) {
  int men = 0, kings = 0;
  board_count_side(b, side, &men, &kings);
  return men * 100 + kings * 175;
}

static int man_dir_ok(int side, int di) {
  if (side == SIDE_RED) return di < 2; /* up the board */
  return di >= 2;                      /* down the board */
}

static int last_row(int side) {
  return side == SIDE_RED ? 0 : 7;
}

static int king_of(int side) {
  return side == SIDE_RED ? SQ_RED_KING : SQ_BLACK_KING;
}

static void add_quiet(const Board *b, int r, int c, int side, int is_king,
                      Move *out, int *n, int max) {
  int di;
  for (di = 0; di < 4; di++) {
    int nr, nc;
    Move m;
    if (!is_king && !man_dir_ok(side, di)) continue;
    nr = r + DR[di];
    nc = c + DC[di];
    if (!board_inb(nr, nc) || b->sq[nr][nc] != SQ_EMPTY) continue;
    if (!board_dark(nr, nc)) continue;
    memset(&m, 0, sizeof(m));
    m.r[0] = r;
    m.c[0] = c;
    m.r[1] = nr;
    m.c[1] = nc;
    m.len = 2;
    if (!is_king && nr == last_row(side)) m.crowned = 1;
    if (*n < max) out[(*n)++] = m;
  }
}

static void search_jumps(Board *b, int r, int c, int side, int is_king,
                         Move *cur, Move *out, int *n, int max,
                         unsigned long long used, int just_crowned) {
  int di, found = 0;

  if (just_crowned) {
    if (cur->captures > 0 && *n < max) out[(*n)++] = *cur;
    return;
  }

  for (di = 0; di < 4; di++) {
    int mr, mc, lr, lc, mid, bit;
    int saved_from, saved_mid, land, now_king, crowned_now;
    if (!is_king && !man_dir_ok(side, di)) continue;
    mr = r + DR[di];
    mc = c + DC[di];
    lr = r + 2 * DR[di];
    lc = c + 2 * DC[di];
    if (!board_inb(lr, lc) || !board_inb(mr, mc)) continue;
    if (b->sq[lr][lc] != SQ_EMPTY) continue;
    mid = b->sq[mr][mc];
    if (!piece_enemy(mid, side)) continue;
    bit = mr * BOARD_N + mc;
    if (used & (1ull << bit)) continue;
    if (cur->len >= MAX_PATH || cur->captures >= MAX_PATH - 1) continue;

    saved_from = b->sq[r][c];
    saved_mid = mid;
    b->sq[r][c] = SQ_EMPTY;
    b->sq[mr][mc] = SQ_EMPTY;
    land = saved_from;
    now_king = is_king;
    crowned_now = 0;
    if (!is_king && lr == last_row(side)) {
      land = king_of(side);
      now_king = 1;
      crowned_now = 1;
    }
    b->sq[lr][lc] = (unsigned char)land;

    cur->r[cur->len] = lr;
    cur->c[cur->len] = lc;
    cur->cap_r[cur->captures] = mr;
    cur->cap_c[cur->captures] = mc;
    cur->cap_kind[cur->captures] = mid;
    cur->len++;
    cur->captures++;
    if (crowned_now) cur->crowned = 1;

    search_jumps(b, lr, lc, side, now_king, cur, out, n, max,
                 used | (1ull << bit), crowned_now);

    cur->len--;
    cur->captures--;
    if (crowned_now) cur->crowned = 0;
    b->sq[lr][lc] = SQ_EMPTY;
    b->sq[mr][mc] = (unsigned char)saved_mid;
    b->sq[r][c] = (unsigned char)saved_from;
    found = 1;
  }

  if (!found && cur->captures > 0 && *n < max) out[(*n)++] = *cur;
}

static int gen_captures(const Board *b, int side, Move *out, int max) {
  Board tmp;
  int r, c, n = 0;
  board_copy(&tmp, b);
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int p = tmp.sq[r][c];
      Move cur;
      if (piece_side(p) != side) continue;
      memset(&cur, 0, sizeof(cur));
      cur.r[0] = r;
      cur.c[0] = c;
      cur.len = 1;
      search_jumps(&tmp, r, c, side, piece_is_king(p), &cur, out, &n, max, 0ull, 0);
    }
  }
  return n;
}

int board_generate(const Board *b, int side, Move *out, int max) {
  int n, r, c;
  if (!b || !out || max <= 0) return 0;
  n = gen_captures(b, side, out, max);
  if (n > 0) return n;
  n = 0;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      int p = b->sq[r][c];
      if (piece_side(p) != side) continue;
      add_quiet(b, r, c, side, piece_is_king(p), out, &n, max);
    }
  }
  return n;
}

int board_has_capture(const Board *b, int side) {
  Move tmp[MAX_MOVES];
  int n = gen_captures(b, side, tmp, MAX_MOVES);
  return n > 0;
}

int board_apply(Board *b, const Move *m) {
  int i, from, dest, side, crowned = 0;
  if (!b || !m || m->len < 2) return 0;
  from = b->sq[m->r[0]][m->c[0]];
  side = piece_side(from);
  if (side < 0) return 0;
  b->sq[m->r[0]][m->c[0]] = SQ_EMPTY;
  for (i = 0; i < m->captures; i++) {
    int cr = m->cap_r[i], cc = m->cap_c[i];
    if (board_inb(cr, cc)) b->sq[cr][cc] = SQ_EMPTY;
  }
  dest = from;
  if (!piece_is_king(from) && m->r[m->len - 1] == last_row(side)) {
    dest = king_of(side);
    crowned = 1;
  }
  b->sq[m->r[m->len - 1]][m->c[m->len - 1]] = (unsigned char)dest;
  return crowned || m->crowned;
}

int move_equal(const Move *a, const Move *b) {
  int i;
  if (!a || !b || a->len != b->len || a->captures != b->captures) return 0;
  for (i = 0; i < a->len; i++) {
    if (a->r[i] != b->r[i] || a->c[i] != b->c[i]) return 0;
  }
  return 1;
}

int move_starts(const Move *m, int r, int c) {
  return m && m->len >= 2 && m->r[0] == r && m->c[0] == c;
}

int move_lands(const Move *m, int r, int c) {
  return m && m->len >= 2 && m->r[m->len - 1] == r && m->c[m->len - 1] == c;
}

int move_next_from(const Move *m, int from_r, int from_c, int *nr, int *nc) {
  int i;
  if (!m) return 0;
  for (i = 0; i < m->len - 1; i++) {
    if (m->r[i] == from_r && m->c[i] == from_c) {
      if (nr) *nr = m->r[i + 1];
      if (nc) *nc = m->c[i + 1];
      return 1;
    }
  }
  return 0;
}

int move_square_at(const Move *m, int i, int *r, int *c) {
  if (!m || i < 0 || i >= m->len) return 0;
  if (r) *r = m->r[i];
  if (c) *c = m->c[i];
  return 1;
}

int board_move_legal(const Board *b, int side, const Move *m) {
  Move mv[MAX_MOVES];
  int n, i;
  if (!b || !m) return 0;
  n = board_generate(b, side, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    if (move_equal(&mv[i], m)) return 1;
  }
  return 0;
}

unsigned board_hash(const Board *b, int side) {
  unsigned h = 2166136261u ^ (unsigned)(side * 16777619u);
  int r, c;
  if (!b) return h;
  for (r = 0; r < BOARD_N; r++) {
    for (c = 0; c < BOARD_N; c++) {
      h ^= (unsigned)b->sq[r][c] + (unsigned)(r * 8 + c) * 17u;
      h *= 16777619u;
    }
  }
  return h;
}

void square_name(int r, int c, char out[3]) {
  if (!out) return;
  out[0] = (char)('a' + c);
  out[1] = (char)('8' - r);
  out[2] = '\0';
}

void move_format(const Move *m, char *buf, int n) {
  char a[3], b[3];
  int i;
  if (!buf || n <= 0) return;
  buf[0] = '\0';
  if (!m || m->len < 2) return;
  square_name(m->r[0], m->c[0], a);
  if (m->captures > 0) {
    snprintf(buf, (size_t)n, "%s", a);
    for (i = 1; i < m->len; i++) {
      char tmp[48];
      square_name(m->r[i], m->c[i], b);
      snprintf(tmp, sizeof(tmp), "%sx%s", buf, b);
      snprintf(buf, (size_t)n, "%s", tmp);
    }
  } else {
    square_name(m->r[1], m->c[1], b);
    snprintf(buf, (size_t)n, "%s-%s", a, b);
  }
}

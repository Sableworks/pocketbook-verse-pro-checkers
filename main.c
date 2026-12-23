#include "inkview.h"
#include "game.h"
#include "learn.h"
#include "sable_mark.h"
#include "game_logo.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef KEY_HOME
#define KEY_HOME 0x1a
#endif

#define APP_DISPLAY_NAME "Checkers"
#define APP_CREDIT "made by Mateusz Blumensztajn (Sableworks)"
#define SPLASH_TIMER_NAME "chk_splash"
#define AI_TIMER_NAME "chk_ai"
#define SPLASH_BRAND_MS 800
#define SPLASH_GAME_MS 900

#define SAVE_FILE FLASHDIR "/.checkers_save.ini"
#define META_FILE FLASHDIR "/.checkers_scores.ini"

#define FONT_TITLE 42
#define FONT_UI 24
#define FONT_SMALL 20

#define COL_BG 0xF3EBDD
#define COL_LIGHT 0xE6D3B0
#define COL_DARK 0x2F5A38
#define COL_DARK_LAST 0x1A5276
#define COL_RED 0xC0392B
#define COL_RED_RIM 0x7B241C
#define COL_BLK 0x222222
#define COL_BLK_RIM 0x111111
#define COL_KING 0xF1C40F
#define COL_SEL 0xFFFFFF
#define COL_MOVE 0xF4F1DE
#define COL_CAP 0xE74C3C
#define COL_HINT 0xF4D03F
#define COL_HUD 0x1B2631
#define COL_BTN 0xD6C4A1
#define COL_BTN_INK 0x1B2631
#define COL_LINE 0x4A3728

enum {
  SCR_SPLASH = 0,
  SCR_MENU,
  SCR_DIFF,
  SCR_PLAY,
  SCR_PAUSE,
  SCR_OVER,
  SCR_SCORES,
  SCR_STATS,
  SCR_RULES,
  SCR_LEARN,
  SCR_LEARN_LIST,
  SCR_DRILL,
  SCR_REVIEW
};

enum {
  BTN_UNDO = 0,
  BTN_HINT,
  BTN_MENU,
  N_PLAY_BTN
};

typedef struct {
  int x, y, w, h;
} Rect;

static struct {
  int sw, sh;
  int screen;
  int splash;
  int splash_phase;
  int menu_sel;
  int learn_sel;
  int pause_sel;
  int diff_sel;
  int score_tab;
  int has_save;
  int play_as;

  ifont *font_title;
  ifont *font_ui;
  ifont *font_small;
  ifont *font_credit;

  Game game;
  Move legal[MAX_MOVES];
  int nlegal;
  int sel_r, sel_c;
  int cur_r, cur_c;
  int path_i;
  Move hint_mv;
  int hint_on;
  int last_r0, last_c0, last_r1, last_c1;
  int last_on;
  int last_ncap;
  int last_cr[MAX_PATH], last_cc[MAX_PATH];
  int thinking;
  int flip;
  char toast[96];

  int bx, by, cell;
  Rect play_btn[N_PLAY_BTN];
  Rect menu_btn[10];
  int n_menu;
  Rect diff_btn[N_DIFF];
  Rect color_btn[2];
  Rect over_btn[5];
  Rect pause_btn[6];
  Rect stats_reset;
  Rect learn_btn[5];
  Rect list_btn[8];
  int n_list;
  int list_sel;
  Rect drill_btn[3];
  Rect review_btn[3];
  Rect diff_back;
  Rect scores_back;
  Rect stats_back;
  Rect rules_back;
  Rect list_back;
  int rules_from;
  int ask_mode;
  int ask_diff;
  int ask_side;

  int drill_kind; /* 0 lesson, 1 puzzle */
  int drill_i;
  int drill_ok;
  Board drill_start;
  const LearnItem *drill;

  ReviewItem review[REVIEW_MAX];
  int review_n;
  int review_i;
  Board review_board;
} ui;

static void draw_screen(void);
static void persist_all(void);
static void go_play(int fresh);
static void after_human_move(void);
static void ai_tick(void);
static void splash_timer(void);
static void update_flip(void);

static int hit(const Rect *r, int x, int y) {
  return r && x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

static void set_rect(Rect *r, int x, int y, int w, int h) {
  r->x = x;
  r->y = y;
  r->w = w;
  r->h = h;
}

static void fill_circle(int cx, int cy, int rad, int color) {
  int y;
  for (y = -rad; y <= rad; y++) {
    int x = 0, rr = rad * rad - y * y;
    if (rr < 0) continue;
    while (x * x < rr) x++;
    if (x > 0) x--;
    if (x >= 0) FillArea(cx - x, cy + y, 2 * x + 1, 1, color);
  }
}

static void draw_ring(int x, int y, int w, int h, int color, int t) {
  int i;
  for (i = 0; i < t; i++) DrawRect(x + i, y + i, w - 2 * i, h - 2 * i, color);
}

static void draw_btn(Rect r, const char *label, int ink, int fill) {
  FillArea(r.x, r.y, r.w, r.h, fill);
  DrawRect(r.x, r.y, r.w, r.h, COL_LINE);
  if (ui.font_ui) SetFont(ui.font_ui, ink);
  DrawTextRect(r.x + 6, r.y, r.w - 12, r.h, label, ALIGN_CENTER | VALIGN_MIDDLE);
}

static const char *save_path(void) { return SAVE_FILE; }
static const char *meta_path(void) { return META_FILE; }

static int file_exists(const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  fclose(f);
  return 1;
}

static void persist_all(void) {
  if (ui.game.status == ST_PLAYING && ui.game.mode != MODE_LEARN)
    game_save(&ui.game, save_path());
  game_save_meta(&ui.game, meta_path());
}

static void reload_legal(void) {
  ui.nlegal = game_legal(&ui.game, ui.legal, MAX_MOVES);
}

static int piece_can_move(int r, int c) {
  int i;
  for (i = 0; i < ui.nlegal; i++) {
    if (move_starts(&ui.legal[i], r, c)) return 1;
  }
  return 0;
}

static int human_turn(void) {
  if (ui.game.status != ST_PLAYING) return 0;
  if (ui.thinking) return 0;
  if (ui.game.mode == MODE_HOTSEAT || ui.game.mode == MODE_LEARN) return 1;
  return ui.game.side == ui.game.player_side;
}

static void update_flip(void) {
  if (ui.game.mode == MODE_LEARN) ui.flip = 0;
  else if (ui.game.mode == MODE_HOTSEAT) ui.flip = (ui.game.side == SIDE_BLACK);
  else ui.flip = (ui.game.player_side == SIDE_BLACK);
}

static void vis_rc(int r, int c, int *vr, int *vc) {
  if (ui.flip) {
    *vr = 7 - r;
    *vc = 7 - c;
  } else {
    *vr = r;
    *vc = c;
  }
}

static void tap_to_sq(int x, int y, int *r, int *c) {
  int vr, vc;
  *r = *c = -1;
  if (ui.cell <= 0) return;
  if (x < ui.bx || y < ui.by) return;
  vc = (x - ui.bx) / ui.cell;
  vr = (y - ui.by) / ui.cell;
  if (vr < 0 || vr >= 8 || vc < 0 || vc >= 8) return;
  if (ui.flip) {
    *r = 7 - vr;
    *c = 7 - vc;
  } else {
    *r = vr;
    *c = vc;
  }
}

static void set_toast(const char *s) {
  snprintf(ui.toast, sizeof(ui.toast), "%s", s ? s : "");
}

static void clear_sel(void) {
  ui.sel_r = ui.sel_c = -1;
  ui.cur_r = ui.cur_c = -1;
  ui.path_i = 0;
}

static void layout_board(void) {
  int hud = 132;
  int bar = 96;
  int gutter = 22;
  int maxw = ui.sw - 20 - gutter;
  int maxh = ui.sh - hud - bar - 16 - gutter;
  int side = maxw < maxh ? maxw : maxh;
  ui.cell = side / 8;
  if (ui.cell < 40) ui.cell = 40;
  side = ui.cell * 8;
  ui.bx = gutter + (ui.sw - gutter - side) / 2;
  ui.by = hud + (maxh - side) / 2;
  if (ui.by < hud) ui.by = hud;
}

static void draw_coords(int bx, int by, int cell) {
  int i;
  char s[2];
  if (!ui.font_small || cell <= 0) return;
  s[1] = '\0';
  SetFont(ui.font_small, COL_HUD);
  for (i = 0; i < 8; i++) {
    int file = ui.flip ? 7 - i : i;
    int rank = ui.flip ? i + 1 : 8 - i;
    s[0] = (char)('a' + file);
    DrawString(bx + i * cell + cell / 2 - 6, by + 8 * cell + 2, s);
    s[0] = (char)('0' + rank);
    DrawString(bx - 16, by + i * cell + cell / 2 - 8, s);
  }
}

static void draw_crown(int cx, int cy, int rad) {
  int s = rad / 3;
  fill_circle(cx - s, cy - s / 2, s / 2 + 1, COL_KING);
  fill_circle(cx, cy - s, s / 2 + 2, COL_KING);
  fill_circle(cx + s, cy - s / 2, s / 2 + 1, COL_KING);
  FillArea(cx - s - 1, cy - 2, 2 * s + 3, s, COL_KING);
}

static void draw_piece_at(int cx, int cy, int rad, int p) {
  int red = (p == SQ_RED || p == SQ_RED_KING);
  int fill = red ? COL_RED : COL_BLK;
  int rim = red ? COL_RED_RIM : COL_BLK_RIM;
  fill_circle(cx, cy, rad, rim);
  fill_circle(cx, cy, rad - 3, fill);
  fill_circle(cx - rad / 4, cy - rad / 4, rad / 5, red ? 0xE74C3C : 0x555555);
  if (piece_is_king(p)) draw_crown(cx, cy, rad);
}

static int hop_matches(const Move *m, int dest_r, int dest_c) {
  if (!move_starts(m, ui.sel_r, ui.sel_c)) return 0;
  if (ui.path_i < 0 || ui.path_i >= m->len - 1) return 0;
  if (m->r[ui.path_i] != ui.cur_r || m->c[ui.path_i] != ui.cur_c) return 0;
  return m->r[ui.path_i + 1] == dest_r && m->c[ui.path_i + 1] == dest_c;
}

static void draw_board_ex(int bx, int by, int cell, int interactive) {
  int r, c, i, k;
  int marks[8][8];
  memset(marks, 0, sizeof(marks));
  if (interactive && ui.sel_r >= 0) {
    marks[ui.sel_r][ui.sel_c] = 1;
    for (k = 1; k <= ui.path_i; k++) {
      for (i = 0; i < ui.nlegal; i++) {
        if (!move_starts(&ui.legal[i], ui.sel_r, ui.sel_c)) continue;
        if (k < ui.legal[i].len) marks[ui.legal[i].r[k]][ui.legal[i].c[k]] = 5;
      }
    }
    for (i = 0; i < ui.nlegal; i++) {
      int nr, nc;
      if (ui.path_i + 1 >= ui.legal[i].len) continue;
      nr = ui.legal[i].r[ui.path_i + 1];
      nc = ui.legal[i].c[ui.path_i + 1];
      if (!hop_matches(&ui.legal[i], nr, nc)) continue;
      marks[nr][nc] = ui.legal[i].captures ? 3 : 2;
    }
  }
  if (interactive && ui.hint_on) {
    for (k = 0; k < ui.hint_mv.len; k++) {
      int hr = ui.hint_mv.r[k], hc = ui.hint_mv.c[k];
      if (board_inb(hr, hc) && marks[hr][hc] == 0) marks[hr][hc] = 4;
    }
  }

  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int vr, vc, x, y, dark, p, mk, last = 0;
      vis_rc(r, c, &vr, &vc);
      x = bx + vc * cell;
      y = by + vr * cell;
      dark = board_dark(r, c);
      FillArea(x, y, cell, cell, dark ? COL_DARK : COL_LIGHT);
      if (ui.last_on && ((r == ui.last_r0 && c == ui.last_c0) ||
                         (r == ui.last_r1 && c == ui.last_c1))) {
        FillArea(x, y, cell, cell, dark ? COL_DARK_LAST : 0xAED6F1);
        last = 1;
      }
      for (i = 0; i < ui.last_ncap; i++) {
        if (ui.last_cr[i] == r && ui.last_cc[i] == c) {
          FillArea(x + cell / 4, y + cell / 4, cell / 2, cell / 2, COL_CAP);
        }
      }
      mk = marks[r][c];
      if (mk == 1 || last) draw_ring(x + 2, y + 2, cell - 4, cell - 4, COL_SEL, 3);
      if (mk == 4) draw_ring(x + 5, y + 5, cell - 10, cell - 10, COL_HINT, 3);
      if (mk == 5) draw_ring(x + 6, y + 6, cell - 12, cell - 12, COL_MOVE, 2);
      p = ui.game.board.sq[r][c];
      if (piece_alive(p)) {
        draw_piece_at(x + cell / 2, y + cell / 2, cell / 2 - 6, p);
      } else if (mk == 2 || mk == 3) {
        fill_circle(x + cell / 2, y + cell / 2, cell / 7,
                    mk == 3 ? COL_CAP : COL_MOVE);
        draw_ring(x + 4, y + 4, cell - 8, cell - 8,
                  mk == 3 ? COL_CAP : 0x1A5276, 2);
      }
      if (interactive && human_turn() && piece_can_move(r, c) && ui.sel_r < 0 &&
          board_has_capture(&ui.game.board, ui.game.side)) {
        draw_ring(x + 2, y + 2, cell - 4, cell - 4, COL_CAP, 3);
      }
    }
  }
  DrawRect(bx - 1, by - 1, cell * 8 + 2, cell * 8 + 2, COL_LINE);
}

static void draw_hud(void) {
  char line[160];
  FillArea(0, 0, ui.sw, ui.by - 4, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(16, 8, ui.sw - 32, 40, APP_DISPLAY_NAME, ALIGN_LEFT | VALIGN_MIDDLE);
  if (ui.game.mode == MODE_AI) {
    snprintf(line, sizeof(line), "Score  %ld", ui.game.score);
    if (ui.font_title) SetFont(ui.font_title, COL_RED);
    DrawTextRect(16, 8, ui.sw - 32, 40, line, ALIGN_RIGHT | VALIGN_MIDDLE);
  }

  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  if (ui.game.mode == MODE_AI) {
    snprintf(line, sizeof(line), "%s  ·  %s%s  ·  ×%d",
             game_status_text(&ui.game),
             ai_diff_name(ui.game.difficulty),
             ui.game.coach_on ? "  ·  Coach" : "",
             ai_score_mult(ui.game.difficulty));
  } else if (ui.game.mode == MODE_LEARN) {
    snprintf(line, sizeof(line), "%s",
             ui.drill ? ui.drill->title : "Learn");
  } else {
    snprintf(line, sizeof(line), "%s  ·  pass the device",
             game_status_text(&ui.game));
  }
  DrawTextRect(16, 50, ui.sw - 32, 24, line, ALIGN_LEFT | VALIGN_MIDDLE);
  snprintf(line, sizeof(line), "Taken %d–%d",
           ui.game.captures_red, ui.game.captures_black);
  DrawTextRect(16, 50, ui.sw - 32, 24, line, ALIGN_RIGHT | VALIGN_MIDDLE);

  if (ui.toast[0]) {
    if (ui.font_small) SetFont(ui.font_small, COL_CAP);
    DrawTextRect(16, 78, ui.sw - 32, 44, ui.toast, ALIGN_CENTER | VALIGN_MIDDLE);
  } else if (ui.game.last_note[0]) {
    if (ui.font_small) SetFont(ui.font_small, COL_DARK_LAST);
    DrawTextRect(16, 78, ui.sw - 32, 44, ui.game.last_note,
                 ALIGN_CENTER | VALIGN_MIDDLE);
  }
}

static void layout_play_buttons(void) {
  int gap = 12;
  int w = (ui.sw - 16 - 2 * gap) / 3;
  int y = ui.sh - 88;
  int h = 72;
  set_rect(&ui.play_btn[BTN_UNDO], 8, y, w, h);
  set_rect(&ui.play_btn[BTN_HINT], 8 + w + gap, y, w, h);
  set_rect(&ui.play_btn[BTN_MENU], 8 + 2 * (w + gap), y, w, h);
}

static void draw_play(void) {
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  layout_board();
  layout_play_buttons();
  draw_hud();
  draw_board_ex(ui.bx, ui.by, ui.cell, 1);
  draw_coords(ui.bx, ui.by, ui.cell);
  draw_btn(ui.play_btn[BTN_UNDO], "Undo", COL_BTN_INK, COL_BTN);
  draw_btn(ui.play_btn[BTN_HINT], "Hint", COL_BTN_INK, COL_BTN);
  draw_btn(ui.play_btn[BTN_MENU], "Menu", 0xFFFFFF, COL_HUD);
  if (ui.thinking && ui.font_small) {
    SetFont(ui.font_small, COL_HUD);
    DrawTextRect(16, ui.sh - 118, ui.sw - 32, 24, "Computer is thinking…",
                 ALIGN_CENTER | VALIGN_MIDDLE);
  }
  FullUpdate();
}

static struct {
  unsigned short width, height, depth, scanline;
  unsigned char data[SABLE_MARK_HEIGHT * SABLE_MARK_SCANLINE];
} sable_mark;

static struct {
  unsigned short width, height, depth, scanline;
  unsigned char data[GAME_LOGO_HEIGHT * GAME_LOGO_SCANLINE];
} game_logo;

static void init_splash_logos(void) {
  sable_mark.width = SABLE_MARK_W;
  sable_mark.height = SABLE_MARK_HEIGHT;
  sable_mark.depth = SABLE_MARK_DEPTH;
  sable_mark.scanline = SABLE_MARK_SCANLINE;
  memcpy(sable_mark.data, sable_mark_data, sizeof(sable_mark_data));
  game_logo.width = GAME_LOGO_W;
  game_logo.height = GAME_LOGO_HEIGHT;
  game_logo.depth = GAME_LOGO_DEPTH;
  game_logo.scanline = GAME_LOGO_SCANLINE;
  memcpy(game_logo.data, game_logo_data, sizeof(game_logo_data));
}

static void draw_centered_logo(const ibitmap *logo) {
  int x = (ui.sw - logo->width) / 2;
  int y = (ui.sh - logo->height) / 2;
  DrawBitmap(x, y, logo);
}

static void draw_splash(void) {
  ClearScreen();
  SetPanelType(0);
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.splash_phase == 0) {
    draw_centered_logo((const ibitmap *)&sable_mark);
    if (ui.font_credit) {
      int credit_w;
      SetFont(ui.font_credit, DGRAY);
      credit_w = StringWidth("made by Mateusz Blumensztajn");
      DrawString((ui.sw - credit_w) / 2, ui.sh - 56, "made by Mateusz Blumensztajn");
    }
  } else {
    draw_centered_logo((const ibitmap *)&game_logo);
  }
  FullUpdate();
}

static void layout_menu(void) {
  int n = ui.has_save ? 8 : 7;
  int i, top, h, gap, w;
  ui.n_menu = n;
  w = ui.sw - 48;
  h = 78;
  gap = 12;
  top = 150;
  if (top + n * (h + gap) > ui.sh - 40) {
    h = (ui.sh - 190) / n - gap;
    if (h < 56) h = 56;
  }
  for (i = 0; i < n; i++) {
    set_rect(&ui.menu_btn[i], 24, top + i * (h + gap), w, h);
  }
}

static const char *menu_label(int i) {
  int k = 0;
  if (ui.has_save) {
    if (i == k++) return "Continue";
  }
  if (i == k++) return "New game vs Computer";
  if (i == k++) return "Two players";
  if (i == k++) return "Learn";
  if (i == k++) return "High scores";
  if (i == k++) return "Statistics";
  if (i == k++) return "How to play";
  return "Exit";
}

static void draw_menu(void) {
  int i;
  ClearScreen();
  SetPanelType(0);
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 28, ui.sw - 40, 56, APP_DISPLAY_NAME,
               ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(20, 84, ui.sw - 40, 40, "English draughts · PocketBook",
               ALIGN_CENTER | VALIGN_MIDDLE);
  layout_menu();
  for (i = 0; i < ui.n_menu; i++) {
    int hi = (i == ui.menu_sel);
    draw_btn(ui.menu_btn[i], menu_label(i),
             hi ? 0xFFFFFF : COL_BTN_INK,
             hi ? COL_HUD : COL_BTN);
  }
  FullUpdate();
}

static void draw_diff(void) {
  static const char *sub[N_DIFF] = {
    "Casual. Often picks a random legal move.",
    "Looks a few moves ahead. Occasional slips.",
    "Reads exchanges (forced jumps) several plies deep.",
    "Long search plus capture follow-through. Rare errors."
  };
  int i, top, h = 88, gap = 10, w = ui.sw - 48;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 16, ui.sw - 40, 44, "Difficulty",
               ALIGN_CENTER | VALIGN_MIDDLE);
  set_rect(&ui.color_btn[0], 24, 68, (ui.sw - 60) / 2, 64);
  set_rect(&ui.color_btn[1], 36 + (ui.sw - 60) / 2, 68, (ui.sw - 60) / 2, 64);
  draw_btn(ui.color_btn[0], "Red (first)",
           ui.play_as == SIDE_RED ? 0xFFFFFF : COL_BTN_INK,
           ui.play_as == SIDE_RED ? COL_RED : COL_BTN);
  draw_btn(ui.color_btn[1], "Black (second)",
           ui.play_as == SIDE_BLACK ? 0xFFFFFF : COL_BTN_INK,
           ui.play_as == SIDE_BLACK ? COL_HUD : COL_BTN);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(24, 138, ui.sw - 48, 28,
               "Tap a level to start. Higher levels score more.",
               ALIGN_CENTER | VALIGN_MIDDLE);
  top = 168;
  h = 80;
  for (i = 0; i < N_DIFF; i++) {
    char lab[80];
    int hi = (i == ui.diff_sel);
    set_rect(&ui.diff_btn[i], 24, top + i * (h + gap), w, h);
    snprintf(lab, sizeof(lab), "%s   ×%d score", ai_diff_name(i), ai_score_mult(i));
    FillArea(ui.diff_btn[i].x, ui.diff_btn[i].y, ui.diff_btn[i].w, ui.diff_btn[i].h,
             hi ? COL_HUD : COL_BTN);
    DrawRect(ui.diff_btn[i].x, ui.diff_btn[i].y, ui.diff_btn[i].w, ui.diff_btn[i].h, COL_LINE);
    if (ui.font_ui) SetFont(ui.font_ui, hi ? 0xFFFFFF : COL_BTN_INK);
    DrawTextRect(ui.diff_btn[i].x + 16, ui.diff_btn[i].y + 6,
                 ui.diff_btn[i].w - 32, 36, lab, ALIGN_LEFT | VALIGN_MIDDLE);
    if (ui.font_small) SetFont(ui.font_small, hi ? 0xEEEEEE : COL_HUD);
    DrawTextRect(ui.diff_btn[i].x + 16, ui.diff_btn[i].y + 42,
                 ui.diff_btn[i].w - 32, 40, sub[i], ALIGN_LEFT | VALIGN_MIDDLE);
  }
  set_rect(&ui.diff_back, 24, ui.sh - 84, ui.sw - 48, 64);
  draw_btn(ui.diff_back, "Back", COL_BTN_INK, COL_BTN);
  FullUpdate();
}

static void draw_pause(void) {
  int i, w = ui.sw - 80, h = 68, gap = 10, top;
  char coach[32];
  const char *labs[6];
  snprintf(coach, sizeof(coach), "Coach: %s", ui.game.coach_on ? "On" : "Off");
  labs[0] = "Resume";
  labs[1] = "Undo";
  labs[2] = "Hint";
  labs[3] = coach;
  labs[4] = "Resign";
  labs[5] = "Main menu";
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 28, ui.sw - 40, 48, "Paused", ALIGN_CENTER | VALIGN_MIDDLE);
  top = 96;
  for (i = 0; i < 6; i++) {
    int hi = (i == ui.pause_sel);
    set_rect(&ui.pause_btn[i], 40, top + i * (h + gap), w, h);
    draw_btn(ui.pause_btn[i], labs[i],
             hi ? 0xFFFFFF : COL_BTN_INK,
             hi ? COL_HUD : (i == 4 ? 0xE6B0AA : COL_BTN));
  }
  FullUpdate();
}

static void draw_over(void) {
  char buf[256];
  const char *title = "Game over";
  int mini, top, w = ui.sw - 48, h = 64;
  if (ui.game.mode == MODE_AI) {
    if (game_is_draw(&ui.game)) title = "Draw";
    else if (game_player_won(&ui.game)) title = "You win";
    else title = "You lose";
  } else {
    title = game_status_text(&ui.game);
  }
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 12, ui.sw - 40, 48, title, ALIGN_CENTER | VALIGN_MIDDLE);
  mini = (ui.sw - 80) / 8;
  if (mini > 52) mini = 52;
  if (mini < 28) mini = 28;
  draw_board_ex((ui.sw - mini * 8) / 2, 64, mini, 0);
  if (ui.game.mode == MODE_AI) {
    snprintf(buf, sizeof(buf),
             "Score  %ld\n%s  ×%d\nTaken  %d–%d    Crowns  %d–%d\n"
             "End bonus  %ld    Hints  %d    Undos  %d",
             ui.game.score, ai_diff_name(ui.game.difficulty),
             ai_score_mult(ui.game.difficulty),
             ui.game.captures_red, ui.game.captures_black,
             ui.game.crowns_red, ui.game.crowns_black,
             ui.game.pts_bonus, ui.game.hints_used, ui.game.undos_used);
  } else {
    snprintf(buf, sizeof(buf), "Taken  %d–%d    Crowns  %d–%d\nMoves  %d",
             ui.game.captures_red, ui.game.captures_black,
             ui.game.crowns_red, ui.game.crowns_black, ui.game.ply);
  }
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(28, 64 + mini * 8 + 12, ui.sw - 56, 140, buf,
               ALIGN_CENTER | VALIGN_TOP);
  top = ui.sh - 5 * (h + 8) - 12;
  set_rect(&ui.over_btn[0], 24, top, w, h);
  set_rect(&ui.over_btn[1], 24, top + h + 8, w, h);
  set_rect(&ui.over_btn[2], 24, top + 2 * (h + 8), w, h);
  set_rect(&ui.over_btn[3], 24, top + 3 * (h + 8), w, h);
  set_rect(&ui.over_btn[4], 24, top + 4 * (h + 8), w, h);
  draw_btn(ui.over_btn[0], "Play again", 0xFFFFFF, COL_HUD);
  draw_btn(ui.over_btn[1], "Review", COL_BTN_INK, COL_BTN);
  draw_btn(ui.over_btn[2],
           ui.game.mode == MODE_HOTSEAT ? "New two-player game" : "Change level",
           COL_BTN_INK, COL_BTN);
  draw_btn(ui.over_btn[3], "High scores", COL_BTN_INK, COL_BTN);
  draw_btn(ui.over_btn[4], "Main menu", COL_BTN_INK, COL_BTN);
  FullUpdate();
}

static void draw_scores(void) {
  char line[128];
  int i, y;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 24, ui.sw - 40, 50, "High scores",
               ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_ui) SetFont(ui.font_ui, COL_HUD);
  snprintf(line, sizeof(line), "%s   ×%d",
           ai_diff_name(ui.score_tab), ai_score_mult(ui.score_tab));
  DrawTextRect(20, 80, ui.sw - 40, 36, line, ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_LINE);
  DrawTextRect(20, 118, ui.sw - 40, 28, "Tap sides or ◄ ► to change level",
               ALIGN_CENTER | VALIGN_MIDDLE);
  y = 160;
  if (ui.game.score_n[ui.score_tab] == 0) {
    if (ui.font_ui) SetFont(ui.font_ui, COL_HUD);
    DrawTextRect(24, 220, ui.sw - 48, 80, "No scores yet.",
                 ALIGN_CENTER | VALIGN_MIDDLE);
  } else {
    for (i = 0; i < ui.game.score_n[ui.score_tab]; i++) {
      ScoreEntry *e = &ui.game.scores[ui.score_tab][i];
      snprintf(line, sizeof(line), "%2d.   %6ld    %d moves",
               i + 1, e->score, e->moves);
      FillArea(24, y, ui.sw - 48, 56, (i & 1) ? COL_BTN : 0xEADDC8);
      if (ui.font_ui) SetFont(ui.font_ui, COL_BTN_INK);
      DrawTextRect(36, y, ui.sw - 72, 56, line, ALIGN_LEFT | VALIGN_MIDDLE);
      y += 60;
    }
  }
  set_rect(&ui.scores_back, 24, ui.sh - 84, ui.sw - 48, 64);
  draw_btn(ui.scores_back, "Back", COL_BTN_INK, COL_BTN);
  FullUpdate();
}

static void draw_stats(void) {
  char line[160];
  int d, y = 130;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 20, ui.sw - 40, 48, "Statistics",
               ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(24, 72, ui.sw - 48, 40, "Games vs computer",
               ALIGN_CENTER | VALIGN_MIDDLE);
  for (d = 0; d < N_DIFF; d++) {
    int t = ui.game.stat_w[d] + ui.game.stat_l[d] + ui.game.stat_d[d];
    snprintf(line, sizeof(line), "%s\n%d wins   %d losses   %d draws   (%d)",
             ai_diff_name(d), ui.game.stat_w[d], ui.game.stat_l[d],
             ui.game.stat_d[d], t);
    FillArea(24, y, ui.sw - 48, 96, COL_BTN);
    DrawRect(24, y, ui.sw - 48, 96, COL_LINE);
    if (ui.font_ui) SetFont(ui.font_ui, COL_BTN_INK);
    DrawTextRect(36, y + 6, ui.sw - 72, 84, line, ALIGN_LEFT | VALIGN_MIDDLE);
    y += 108;
  }
  set_rect(&ui.stats_reset, 24, ui.sh - 168, ui.sw - 48, 64);
  draw_btn(ui.stats_reset, "Reset records", COL_BTN_INK, 0xE6B0AA);
  set_rect(&ui.stats_back, 24, ui.sh - 84, ui.sw - 48, 64);
  draw_btn(ui.stats_back, "Back", COL_BTN_INK, COL_BTN);
  FullUpdate();
}

static void draw_rules(void) {
  const char *text =
      "English / American checkers on an 8×8 board.\n\n"
      "Red moves first. You may play Red or Black — your side sits at the bottom. "
      "Men walk diagonally forward. Kings walk one square in any diagonal.\n\n"
      "Jumping is mandatory. If several jumps exist, tap each landing to choose "
      "the path. A man that reaches the last rank becomes a king and stops.\n\n"
      "Score (vs computer): 30 per capture, +30 for a king, 50 for crowning, "
      "multi-jump bonus, then a win bonus. Difficulty multiplies points "
      "(Easy ×1 … Expert ×4). Hint −20 only if you play it. Undo −10.\n\n"
      "Draw: 40 quiet moves each, the same position three times, or a short "
      "king ending with no progress.\n\n"
      "Orange ring = you must jump. Blue squares = last move. "
      "Learn has lessons, puzzles, and Coach. "
      "◄ ► cycle pieces. Home leaves the app.";
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 16, ui.sw - 40, 44, "How to play",
               ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(28, 68, ui.sw - 56, ui.sh - 168, text, ALIGN_LEFT | VALIGN_TOP);
  set_rect(&ui.rules_back, 24, ui.sh - 84, ui.sw - 48, 64);
  draw_btn(ui.rules_back, "Back", COL_BTN_INK, COL_BTN);
  FullUpdate();
}

static int bits_count(int bits, int n) {
  int i, c = 0;
  for (i = 0; i < n; i++) if (bits & (1 << i)) c++;
  return c;
}

static void draw_learn(void) {
  char lab[64];
  int i, top = 150, h = 78, gap = 12, w = ui.sw - 48;
  const char *base[] = {"Lessons", "Puzzles", "Coach", "How to play", "Back"};
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 28, ui.sw - 40, 50, "Learn", ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(24, 84, ui.sw - 48, 48,
               "Short board tasks, then Coach in a real game.",
               ALIGN_CENTER | VALIGN_MIDDLE);
  for (i = 0; i < 5; i++) {
    set_rect(&ui.learn_btn[i], 24, top + i * (h + gap), w, h);
    if (i == 0)
      snprintf(lab, sizeof(lab), "Lessons   %d / %d",
               bits_count(ui.game.lesson_bits, N_LESSONS), N_LESSONS);
    else if (i == 1)
      snprintf(lab, sizeof(lab), "Puzzles   %d / %d",
               bits_count(ui.game.puzzle_bits, N_PUZZLES), N_PUZZLES);
    else if (i == 2)
      snprintf(lab, sizeof(lab), "Coach in games: %s",
               ui.game.coach_on ? "On" : "Off");
    else
      snprintf(lab, sizeof(lab), "%s", base[i]);
    draw_btn(ui.learn_btn[i], lab,
             i == ui.learn_sel ? 0xFFFFFF : COL_BTN_INK,
             i == ui.learn_sel ? COL_HUD : COL_BTN);
  }
  FullUpdate();
}

static void draw_learn_list(void) {
  int i, n, top = 110, h, gap = 8, w = ui.sw - 48;
  int bits = ui.drill_kind ? ui.game.puzzle_bits : ui.game.lesson_bits;
  n = ui.drill_kind ? N_PUZZLES : N_LESSONS;
  ui.n_list = n;
  h = (ui.sh - top - 24) / n - gap;
  if (h > 72) h = 72;
  if (h < 52) h = 52;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 20, ui.sw - 40, 44,
               ui.drill_kind ? "Puzzles" : "Lessons",
               ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(24, 68, ui.sw - 48, 32, "Tap a task. Back returns to Learn.",
               ALIGN_CENTER | VALIGN_MIDDLE);
  for (i = 0; i < n; i++) {
    const LearnItem *it = ui.drill_kind ? learn_puzzle(i) : learn_lesson(i);
    char lab[80];
    set_rect(&ui.list_btn[i], 24, top + i * (h + gap), w, h);
    snprintf(lab, sizeof(lab), "%s%s",
             (bits & (1 << i)) ? "Done  ·  " : "", it ? it->title : "");
    draw_btn(ui.list_btn[i], lab, i == ui.list_sel ? 0xFFFFFF : COL_BTN_INK,
             i == ui.list_sel ? COL_HUD : ((bits & (1 << i)) ? 0xCDE6D0 : COL_BTN));
  }
  FullUpdate();
}

static void layout_drill_board(void) {
  int hud = 168;
  int bar = 96;
  int gutter = 22;
  int maxw = ui.sw - 20 - gutter;
  int maxh = ui.sh - hud - bar - 16 - gutter;
  int side = maxw < maxh ? maxw : maxh;
  ui.cell = side / 8;
  if (ui.cell < 40) ui.cell = 40;
  side = ui.cell * 8;
  ui.bx = gutter + (ui.sw - gutter - side) / 2;
  ui.by = hud + (maxh - side) / 2;
  if (ui.by < hud) ui.by = hud;
}

static void draw_drill(void) {
  int gap = 12, w, y, h = 72;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  layout_drill_board();
  if (ui.font_ui) SetFont(ui.font_ui, COL_HUD);
  DrawTextRect(16, 8, ui.sw - 32, 32,
               ui.drill ? ui.drill->title : "Learn",
               ALIGN_LEFT | VALIGN_MIDDLE);
  if (ui.font_small) SetFont(ui.font_small, COL_HUD);
  DrawTextRect(16, 42, ui.sw - 32, 72,
               ui.drill ? ui.drill->task : "",
               ALIGN_LEFT | VALIGN_TOP);
  if (ui.toast[0]) {
    SetFont(ui.font_small, ui.drill_ok ? COL_DARK : COL_CAP);
    DrawTextRect(16, 116, ui.sw - 32, 44, ui.toast, ALIGN_CENTER | VALIGN_MIDDLE);
  }
  draw_board_ex(ui.bx, ui.by, ui.cell, 1);
  draw_coords(ui.bx, ui.by, ui.cell);
  w = (ui.sw - 16 - 2 * gap) / 3;
  y = ui.sh - 88;
  set_rect(&ui.drill_btn[0], 8, y, w, h);
  set_rect(&ui.drill_btn[1], 8 + w + gap, y, w, h);
  set_rect(&ui.drill_btn[2], 8 + 2 * (w + gap), y, w, h);
  draw_btn(ui.drill_btn[0], "Retry", COL_BTN_INK, COL_BTN);
  draw_btn(ui.drill_btn[1], ui.drill_ok ? "Next" : "Show", COL_BTN_INK, COL_BTN);
  draw_btn(ui.drill_btn[2], "Learn", 0xFFFFFF, COL_HUD);
  FullUpdate();
}

static void review_show_ply(int ply) {
  int i;
  ui.review_board = ui.game.start_board;
  ui.game.board = ui.review_board;
  ui.last_on = 0;
  ui.last_ncap = 0;
  for (i = 0; i <= ply && i < ui.game.movelog_n; i++) {
    const Move *m = &ui.game.movelog[i];
    int k;
    board_apply(&ui.game.board, m);
    ui.last_r0 = m->r[0];
    ui.last_c0 = m->c[0];
    ui.last_r1 = m->r[m->len - 1];
    ui.last_c1 = m->c[m->len - 1];
    ui.last_on = 1;
    ui.last_ncap = m->captures;
    for (k = 0; k < m->captures && k < MAX_PATH; k++) {
      ui.last_cr[k] = m->cap_r[k];
      ui.last_cc[k] = m->cap_c[k];
    }
  }
}

static void draw_review(void) {
  char line[96];
  int mini, top, w, h = 68;
  ClearScreen();
  FillArea(0, 0, ui.sw, ui.sh, COL_BG);
  if (ui.font_title) SetFont(ui.font_title, COL_HUD);
  DrawTextRect(20, 12, ui.sw - 40, 40, "Review", ALIGN_CENTER | VALIGN_MIDDLE);
  if (ui.review_n > 0) {
    snprintf(line, sizeof(line), "Moment %d / %d   ·   move %d",
             ui.review_i + 1, ui.review_n, ui.review[ui.review_i].ply + 1);
    if (ui.font_small) SetFont(ui.font_small, COL_HUD);
    DrawTextRect(20, 54, ui.sw - 40, 28, line, ALIGN_CENTER | VALIGN_MIDDLE);
    DrawTextRect(24, 84, ui.sw - 48, 56, ui.review[ui.review_i].text,
                 ALIGN_CENTER | VALIGN_TOP);
  }
  mini = (ui.sw - 80) / 8;
  if (mini > 56) mini = 56;
  draw_board_ex((ui.sw - mini * 8) / 2, 148, mini, 0);
  top = ui.sh - 3 * (h + 10) - 16;
  w = ui.sw - 48;
  set_rect(&ui.review_btn[0], 24, top, w, h);
  set_rect(&ui.review_btn[1], 24, top + h + 10, w, h);
  set_rect(&ui.review_btn[2], 24, top + 2 * (h + 10), w, h);
  draw_btn(ui.review_btn[0], "Previous", COL_BTN_INK, COL_BTN);
  draw_btn(ui.review_btn[1], "Next", COL_BTN_INK, COL_BTN);
  draw_btn(ui.review_btn[2], "Back", 0xFFFFFF, COL_HUD);
  FullUpdate();
}

static void draw_screen(void) {
  switch (ui.screen) {
    case SCR_SPLASH: draw_splash(); break;
    case SCR_MENU: draw_menu(); break;
    case SCR_DIFF: draw_diff(); break;
    case SCR_PLAY: draw_play(); break;
    case SCR_PAUSE: draw_pause(); break;
    case SCR_OVER: draw_over(); break;
    case SCR_SCORES: draw_scores(); break;
    case SCR_STATS: draw_stats(); break;
    case SCR_RULES: draw_rules(); break;
    case SCR_LEARN: draw_learn(); break;
    case SCR_LEARN_LIST: draw_learn_list(); break;
    case SCR_DRILL: draw_drill(); break;
    case SCR_REVIEW: draw_review(); break;
    default: draw_menu(); break;
  }
}

static void go_menu(void) {
  ui.screen = SCR_MENU;
  ui.has_save = file_exists(save_path());
  layout_menu();
  if (ui.menu_sel >= ui.n_menu) ui.menu_sel = 0;
  draw_screen();
}

static void finish_match(void) {
  ui.thinking = 0;
  ui.hint_on = 0;
  clear_sel();
  if (ui.game.mode == MODE_AI) {
    game_add_highscore(&ui.game, (long)time(0));
  }
  ui.review_n = review_collect(&ui.game.start_board, ui.game.player_side,
                               ui.game.movelog, ui.game.movelog_n,
                               ui.review, REVIEW_MAX);
  ui.review_i = 0;
  remove(save_path());
  persist_all();
  ui.has_save = 0;
  ui.screen = SCR_OVER;
  draw_screen();
}

static void remember_move(const Move *m) {
  int i;
  ui.last_r0 = m->r[0];
  ui.last_c0 = m->c[0];
  ui.last_r1 = m->r[m->len - 1];
  ui.last_c1 = m->c[m->len - 1];
  ui.last_on = 1;
  ui.last_ncap = m->captures;
  if (ui.last_ncap > MAX_PATH) ui.last_ncap = MAX_PATH;
  for (i = 0; i < ui.last_ncap; i++) {
    ui.last_cr[i] = m->cap_r[i];
    ui.last_cc[i] = m->cap_c[i];
  }
}

static void apply_move(const Move *m) {
  remember_move(m);
  if (ui.hint_on && move_equal(m, &ui.hint_mv)) game_charge_hint(&ui.game);
  ui.hint_on = 0;
  clear_sel();
  set_toast("");
  if (!game_play(&ui.game, m)) return;
  update_flip();
  reload_legal();
  if (ui.game.status != ST_PLAYING) {
    finish_match();
    return;
  }
  persist_all();
}

static void ai_tick(void) {
  Move m;
  if (ui.screen != SCR_PLAY) return;
  if (ui.game.status != ST_PLAYING) return;
  if (ui.game.mode != MODE_AI) return;
  if (ui.game.side == ui.game.player_side) return;
  ShowHourglass();
  if (!ai_choose(&ui.game.board, ui.game.side, ui.game.difficulty,
                 ui.game.ply, &ui.game.rng, &m)) {
    HideHourglass();
    ui.thinking = 0;
    ui.game.status = (ui.game.side == SIDE_RED) ? ST_WIN_BLACK : ST_WIN_RED;
    game_finish_score(&ui.game);
    finish_match();
    return;
  }
  apply_move(&m);
  HideHourglass();
  ui.thinking = 0;
  if (ui.screen == SCR_PLAY) draw_play();
}

static void after_human_move(void) {
  if (ui.game.status != ST_PLAYING) return;
  if (ui.game.mode == MODE_AI && ui.game.side != ui.game.player_side) {
    ui.thinking = 1;
    draw_play();
    SetHardTimer(AI_TIMER_NAME, ai_tick, 280);
    return;
  }
  draw_play();
}

static void start_new(int mode, int diff, int player_side) {
  remove(save_path());
  ui.has_save = 0;
  game_init(&ui.game, mode, diff, player_side, (unsigned)time(0));
  clear_sel();
  ui.hint_on = ui.last_on = 0;
  ui.last_ncap = 0;
  ui.thinking = 0;
  set_toast("");
  if (!ui.game.seen_tip) {
    set_toast("Tap a piece, then a square. Orange = must jump.");
    ui.game.seen_tip = 1;
  }
  update_flip();
  reload_legal();
  persist_all();
  go_play(0);
}

static void restore_last_move(void) {
  if (ui.game.movelog_n <= 0) {
    ui.last_on = 0;
    ui.last_ncap = 0;
    return;
  }
  remember_move(&ui.game.movelog[ui.game.movelog_n - 1]);
}

static void go_play(int fresh) {
  (void)fresh;
  ui.screen = SCR_PLAY;
  clear_sel();
  ui.thinking = 0;
  restore_last_move();
  update_flip();
  reload_legal();
  SetPanelType(0);
  draw_play();
  if (ui.game.mode == MODE_AI && ui.game.side != ui.game.player_side &&
      ui.game.status == ST_PLAYING) {
    ui.thinking = 1;
    SetHardTimer(AI_TIMER_NAME, ai_tick, 280);
  }
}

static void do_undo(void) {
  int vs_ai = (ui.game.mode == MODE_AI);
  if (ui.thinking) return;
  if (!game_undo(&ui.game, vs_ai)) {
    if (vs_ai) game_undo(&ui.game, 0);
  }
  clear_sel();
  ui.hint_on = 0;
  restore_last_move();
  set_toast("");
  update_flip();
  reload_legal();
  persist_all();
  if (ui.screen == SCR_PAUSE) ui.screen = SCR_PLAY;
  if (ui.game.mode == MODE_AI && ui.game.side != ui.game.player_side &&
      ui.game.status == ST_PLAYING) {
    ui.thinking = 1;
    draw_play();
    SetHardTimer(AI_TIMER_NAME, ai_tick, 280);
    return;
  }
  draw_play();
}

static void do_hint(void) {
  Move m;
  if (!human_turn()) return;
  if (ui.nlegal <= 0) return;
  ShowHourglass();
  if (!ai_choose(&ui.game.board, ui.game.side,
                 ui.game.difficulty < DIFF_HARD ? DIFF_HARD : ui.game.difficulty,
                 ui.game.ply, &ui.game.rng, &m)) {
    HideHourglass();
    return;
  }
  HideHourglass();
  ui.hint_mv = m;
  ui.hint_on = 1;
  if (ui.game.coach_on) {
    char why[96];
    coach_hint_text(&ui.game.board, ui.game.side, &m, why, (int)sizeof(why));
    set_toast(why);
  } else {
    set_toast("Hint shown — points drop only if you play it.");
  }
  if (ui.screen == SCR_PAUSE) ui.screen = SCR_PLAY;
  draw_play();
}

static void go_learn(void) {
  ui.screen = SCR_LEARN;
  draw_learn();
}

static void begin_asked_game(void) {
  start_new(ui.ask_mode, ui.ask_diff, ui.ask_side);
}

static void newgame_cb(int button) {
  if (button != 1) return;
  begin_asked_game();
}

static void request_new(int mode, int diff, int player_side) {
  ui.ask_mode = mode;
  ui.ask_diff = diff;
  ui.ask_side = player_side;
  if (ui.has_save || file_exists(save_path())) {
    Dialog(ICON_QUESTION, APP_DISPLAY_NAME,
           "Start a new game? The saved game will be lost.",
           "New game", "Cancel", newgame_cb);
    return;
  }
  begin_asked_game();
}

static void start_drill(int kind, int idx) {
  const LearnItem *it = kind ? learn_puzzle(idx) : learn_lesson(idx);
  if (!it) return;
  ui.drill_kind = kind;
  ui.drill_i = idx;
  ui.drill = it;
  ui.drill_ok = 0;
  learn_load(&ui.drill_start, it);
  game_init(&ui.game, MODE_LEARN, ui.game.difficulty, SIDE_RED, 1);
  game_load_board(&ui.game, &ui.drill_start, SIDE_RED);
  clear_sel();
  ui.hint_on = ui.last_on = 0;
  ui.last_ncap = 0;
  set_toast("");
  update_flip();
  reload_legal();
  ui.screen = SCR_DRILL;
  draw_drill();
}

static void drill_retry(void) {
  start_drill(ui.drill_kind, ui.drill_i);
}

static void drill_show(void) {
  Move mv[MAX_MOVES];
  Board after;
  int n, i;
  if (!ui.drill) return;
  n = board_generate(&ui.drill_start, SIDE_RED, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    board_copy(&after, &ui.drill_start);
    board_apply(&after, &mv[i]);
    if (learn_success(ui.drill, &ui.drill_start, SIDE_RED, &mv[i], &after)) {
      ui.hint_mv = mv[i];
      ui.hint_on = 1;
      set_toast(ui.drill->hint);
      draw_drill();
      return;
    }
  }
}

static void drill_next(void) {
  int n = ui.drill_kind ? N_PUZZLES : N_LESSONS;
  if (ui.drill_i + 1 < n) start_drill(ui.drill_kind, ui.drill_i + 1);
  else {
    ui.screen = SCR_LEARN_LIST;
    draw_learn_list();
  }
}

static void drill_apply(const Move *m) {
  Board before, after;
  before = ui.game.board;
  after = before;
  board_apply(&after, m);
  remember_move(m);
  clear_sel();
  ui.hint_on = 0;
  if (learn_success(ui.drill, &before, SIDE_RED, m, &after)) {
    ui.game.board = after;
    ui.drill_ok = 1;
    if (ui.drill_kind) ui.game.puzzle_bits |= (1 << ui.drill_i);
    else ui.game.lesson_bits |= (1 << ui.drill_i);
    persist_all();
    set_toast("Good.");
  } else {
    ui.game.board = ui.drill_start;
    reload_legal();
    set_toast(ui.drill->fail);
  }
  reload_legal();
  draw_drill();
}

static void restore_final_board(void) {
  int i;
  ui.game.board = ui.game.start_board;
  for (i = 0; i < ui.game.movelog_n; i++)
    board_apply(&ui.game.board, &ui.game.movelog[i]);
}

static void open_review(void) {
  if (ui.review_n <= 0) {
    ui.review_n = review_collect(&ui.game.start_board, ui.game.player_side,
                                 ui.game.movelog, ui.game.movelog_n,
                                 ui.review, REVIEW_MAX);
  }
  if (ui.review_n <= 0) return;
  ui.review_i = 0;
  review_show_ply(ui.review[0].ply);
  ui.screen = SCR_REVIEW;
  draw_review();
}

static void resign_cb(int button) {
  if (button != 1) return;
  if (ui.game.mode == MODE_AI) {
    ui.game.status = (ui.game.player_side == SIDE_RED) ? ST_WIN_BLACK : ST_WIN_RED;
    ui.game.stat_l[ui.game.difficulty]++;
  } else {
    ui.game.status = (ui.game.side == SIDE_RED) ? ST_WIN_BLACK : ST_WIN_RED;
  }
  finish_match();
}

static void try_resign(void) {
  Dialog(ICON_QUESTION, APP_DISPLAY_NAME,
         "Resign this game?", "Resign", "Cancel", resign_cb);
}

static void reset_cb(int button) {
  if (button != 1) return;
  game_clear_stats(&ui.game);
  persist_all();
  draw_stats();
}

static int collect_hop(int dest_r, int dest_c, Move *out, int *nhits) {
  int i, hits = 0;
  Move found;
  memset(&found, 0, sizeof(found));
  for (i = 0; i < ui.nlegal; i++) {
    if (!hop_matches(&ui.legal[i], dest_r, dest_c)) continue;
    found = ui.legal[i];
    hits++;
  }
  if (nhits) *nhits = hits;
  if (hits >= 1 && out) *out = found;
  return hits;
}

static void drill_tap(int x, int y) {
  int r, c, hits;
  Move m;
  int must;
  if (hit(&ui.drill_btn[0], x, y)) {
    drill_retry();
    return;
  }
  if (hit(&ui.drill_btn[1], x, y)) {
    if (ui.drill_ok) drill_next();
    else drill_show();
    return;
  }
  if (hit(&ui.drill_btn[2], x, y)) {
    ui.screen = SCR_LEARN;
    draw_learn();
    return;
  }
  if (ui.drill_ok) return;
  tap_to_sq(x, y, &r, &c);
  if (r < 0) return;
  must = board_has_capture(&ui.game.board, ui.game.side);
  if (ui.sel_r >= 0) {
    hits = collect_hop(r, c, &m, 0);
    if (hits == 1) {
      drill_apply(&m);
      return;
    }
    if (hits > 1) {
      ui.path_i++;
      ui.cur_r = r;
      ui.cur_c = c;
      set_toast("Choose the next landing.");
      draw_drill();
      return;
    }
    if (r == ui.sel_r && c == ui.sel_c && ui.path_i == 0) {
      clear_sel();
      set_toast("");
      draw_drill();
      return;
    }
  }
  if (piece_side(ui.game.board.sq[r][c]) == ui.game.side && piece_can_move(r, c)) {
    ui.sel_r = ui.cur_r = r;
    ui.sel_c = ui.cur_c = c;
    ui.path_i = 0;
    set_toast(must ? "Jump with this piece." : "");
    draw_drill();
    return;
  }
  if (must) {
    set_toast("You must jump.");
    draw_drill();
  }
}

static void play_tap(int x, int y) {
  int r, c, hits;
  Move m;
  int must = board_has_capture(&ui.game.board, ui.game.side);
  if (ui.thinking) return;
  if (hit(&ui.play_btn[BTN_UNDO], x, y)) {
    do_undo();
    return;
  }
  if (hit(&ui.play_btn[BTN_HINT], x, y)) {
    do_hint();
    return;
  }
  if (hit(&ui.play_btn[BTN_MENU], x, y)) {
    ui.screen = SCR_PAUSE;
    ui.pause_sel = 0;
    draw_screen();
    return;
  }
  if (!human_turn()) return;
  tap_to_sq(x, y, &r, &c);
  if (r < 0) return;

  if (ui.sel_r >= 0) {
    hits = collect_hop(r, c, &m, 0);
    if (hits == 1) {
      Board before = ui.game.board;
      int mover = ui.game.side;
      apply_move(&m);
      if (ui.screen == SCR_PLAY && ui.game.coach_on && ui.game.mode == MODE_AI) {
        char note[96];
        coach_after_move(&before, mover, &m, &ui.game.board, note, (int)sizeof(note));
        if (note[0]) set_toast(note);
      }
      after_human_move();
      return;
    }
    if (hits > 1) {
      ui.path_i++;
      ui.cur_r = r;
      ui.cur_c = c;
      set_toast("Choose the next landing.");
      draw_play();
      return;
    }
    if (r == ui.sel_r && c == ui.sel_c && ui.path_i == 0) {
      clear_sel();
      set_toast("");
      draw_play();
      return;
    }
  }

  if (piece_side(ui.game.board.sq[r][c]) == ui.game.side && piece_can_move(r, c)) {
    ui.sel_r = ui.cur_r = r;
    ui.sel_c = ui.cur_c = c;
    ui.path_i = 0;
    set_toast(must ? "Jump with this piece." : "");
    draw_play();
    return;
  }

  if (ui.sel_r < 0 && !piece_alive(ui.game.board.sq[r][c])) return;
  if (must) {
    set_toast("You must jump.");
    draw_play();
    return;
  }
  if (ui.sel_r >= 0) {
    clear_sel();
    set_toast("");
    draw_play();
  }
}

static void cycle_piece(int dir) {
  int rs[32], cs[32], n = 0, i, cur = -1, nxt;
  if (!human_turn()) return;
  for (i = 0; i < ui.nlegal; i++) {
    int r = ui.legal[i].r[0], c = ui.legal[i].c[0], j, dup = 0;
    for (j = 0; j < n; j++) {
      if (rs[j] == r && cs[j] == c) {
        dup = 1;
        break;
      }
    }
    if (!dup && n < 32) {
      rs[n] = r;
      cs[n] = c;
      n++;
    }
  }
  if (n <= 0) return;
  for (i = 0; i < n; i++) {
    if (rs[i] == ui.sel_r && cs[i] == ui.sel_c) cur = i;
  }
  if (cur < 0) nxt = (dir > 0) ? 0 : n - 1;
  else nxt = (cur + dir + n) % n;
  ui.sel_r = ui.cur_r = rs[nxt];
  ui.sel_c = ui.cur_c = cs[nxt];
  ui.path_i = 0;
  set_toast("");
  draw_play();
}

static void activate_menu(int i) {
  const char *lab = menu_label(i);
  if (!lab) return;
  if (strcmp(lab, "Continue") == 0) {
    if (game_load(&ui.game, save_path()) && ui.game.status == ST_PLAYING) {
      go_play(0);
    } else {
      ui.has_save = 0;
      draw_menu();
    }
    return;
  }
  if (strcmp(lab, "New game vs Computer") == 0) {
    ui.screen = SCR_DIFF;
    ui.diff_sel = ui.game.difficulty;
    ui.play_as = ui.game.player_side == SIDE_BLACK ? SIDE_BLACK : SIDE_RED;
    draw_screen();
    return;
  }
  if (strcmp(lab, "Two players") == 0) {
    request_new(MODE_HOTSEAT, ui.game.difficulty, SIDE_RED);
    return;
  }
  if (strcmp(lab, "Learn") == 0) {
    go_learn();
    return;
  }
  if (strcmp(lab, "High scores") == 0) {
    ui.screen = SCR_SCORES;
    ui.score_tab = ui.game.difficulty;
    draw_screen();
    return;
  }
  if (strcmp(lab, "Statistics") == 0) {
    ui.screen = SCR_STATS;
    draw_screen();
    return;
  }
  if (strcmp(lab, "How to play") == 0) {
    ui.rules_from = SCR_MENU;
    ui.screen = SCR_RULES;
    draw_screen();
    return;
  }
  persist_all();
  CloseApp();
}

static void splash_finish(void) {
  if (!ui.splash) return;
  ui.splash = 0;
  ClearTimer(splash_timer);
  go_menu();
}

static void splash_advance(void) {
  if (!ui.splash) return;
  if (ui.splash_phase == 0) {
    ui.splash_phase = 1;
    draw_splash();
    SetHardTimer(SPLASH_TIMER_NAME, splash_timer, SPLASH_GAME_MS);
    return;
  }
  splash_finish();
}

static void splash_timer(void) {
  splash_advance();
}

static int handle_key(int key) {
  if (key == KEY_HOME) {
    persist_all();
    CloseApp();
    return 1;
  }
  if (ui.screen == SCR_SPLASH) {
    splash_finish();
    return 1;
  }
  if (ui.screen == SCR_MENU) {
    if (key == KEY_UP || key == KEY_PREV || key == KEY_PREV2) {
      if (ui.menu_sel > 0) ui.menu_sel--;
      draw_menu();
      return 1;
    }
    if (key == KEY_DOWN || key == KEY_NEXT || key == KEY_NEXT2) {
      if (ui.menu_sel + 1 < ui.n_menu) ui.menu_sel++;
      draw_menu();
      return 1;
    }
    if (key == KEY_OK || key == KEY_MENU) {
      activate_menu(ui.menu_sel);
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_DIFF) {
    if (key == KEY_LEFT) {
      ui.play_as = SIDE_RED;
      draw_diff();
      return 1;
    }
    if (key == KEY_RIGHT) {
      ui.play_as = SIDE_BLACK;
      draw_diff();
      return 1;
    }
    if (key == KEY_UP || key == KEY_PREV || key == KEY_PREV2) {
      if (ui.diff_sel > 0) ui.diff_sel--;
      draw_diff();
      return 1;
    }
    if (key == KEY_DOWN || key == KEY_NEXT || key == KEY_NEXT2) {
      if (ui.diff_sel + 1 < N_DIFF) ui.diff_sel++;
      draw_diff();
      return 1;
    }
    if (key == KEY_OK) {
      request_new(MODE_AI, ui.diff_sel, ui.play_as);
      return 1;
    }
    if (key == KEY_BACK) {
      go_menu();
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_LEARN) {
    if (key == KEY_BACK) {
      go_menu();
      return 1;
    }
    if (key == KEY_UP || key == KEY_PREV || key == KEY_PREV2) {
      if (ui.learn_sel > 0) ui.learn_sel--;
      draw_learn();
      return 1;
    }
    if (key == KEY_DOWN || key == KEY_NEXT || key == KEY_NEXT2) {
      if (ui.learn_sel < 4) ui.learn_sel++;
      draw_learn();
      return 1;
    }
    if (key == KEY_OK) {
      if (ui.learn_sel == 0) {
        ui.drill_kind = 0;
        ui.list_sel = 0;
        ui.screen = SCR_LEARN_LIST;
        draw_learn_list();
      } else if (ui.learn_sel == 1) {
        ui.drill_kind = 1;
        ui.list_sel = 0;
        ui.screen = SCR_LEARN_LIST;
        draw_learn_list();
      } else if (ui.learn_sel == 2) {
        ui.game.coach_on = !ui.game.coach_on;
        persist_all();
        draw_learn();
      } else if (ui.learn_sel == 3) {
        ui.rules_from = SCR_LEARN;
        ui.screen = SCR_RULES;
        draw_rules();
      } else {
        go_menu();
      }
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_LEARN_LIST) {
    int n = ui.drill_kind ? N_PUZZLES : N_LESSONS;
    if (key == KEY_BACK) {
      go_learn();
      return 1;
    }
    if (key == KEY_UP || key == KEY_PREV || key == KEY_PREV2) {
      if (ui.list_sel > 0) ui.list_sel--;
      draw_learn_list();
      return 1;
    }
    if (key == KEY_DOWN || key == KEY_NEXT || key == KEY_NEXT2) {
      if (ui.list_sel + 1 < n) ui.list_sel++;
      draw_learn_list();
      return 1;
    }
    if (key == KEY_OK) {
      start_drill(ui.drill_kind, ui.list_sel);
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_DRILL) {
    if (key == KEY_BACK) {
      ui.screen = SCR_LEARN_LIST;
      draw_learn_list();
      return 1;
    }
    if (key == KEY_OK && ui.drill_ok) {
      drill_next();
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_REVIEW) {
    if (key == KEY_BACK) {
      restore_final_board();
      ui.screen = SCR_OVER;
      draw_over();
      return 1;
    }
    if (key == KEY_PREV || key == KEY_LEFT || key == KEY_PREV2) {
      if (ui.review_i > 0) ui.review_i--;
      review_show_ply(ui.review[ui.review_i].ply);
      draw_review();
      return 1;
    }
    if (key == KEY_NEXT || key == KEY_RIGHT || key == KEY_NEXT2) {
      if (ui.review_i + 1 < ui.review_n) ui.review_i++;
      review_show_ply(ui.review[ui.review_i].ply);
      draw_review();
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_PLAY) {
    if (key == KEY_BACK || key == KEY_MENU) {
      ui.screen = SCR_PAUSE;
      ui.pause_sel = 0;
      draw_screen();
      return 1;
    }
    if (key == KEY_PREV || key == KEY_PREV2 || key == KEY_UP || key == KEY_LEFT) {
      cycle_piece(-1);
      return 1;
    }
    if (key == KEY_NEXT || key == KEY_NEXT2 || key == KEY_DOWN || key == KEY_RIGHT) {
      cycle_piece(1);
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_PAUSE) {
    if (key == KEY_BACK) {
      ui.screen = SCR_PLAY;
      draw_play();
      return 1;
    }
    if (key == KEY_UP || key == KEY_PREV || key == KEY_PREV2) {
      if (ui.pause_sel > 0) ui.pause_sel--;
      draw_pause();
      return 1;
    }
    if (key == KEY_DOWN || key == KEY_NEXT || key == KEY_NEXT2) {
      if (ui.pause_sel < 5) ui.pause_sel++;
      draw_pause();
      return 1;
    }
    if (key == KEY_OK) {
      if (ui.pause_sel == 0) {
        ui.screen = SCR_PLAY;
        draw_play();
      } else if (ui.pause_sel == 1) do_undo();
      else if (ui.pause_sel == 2) do_hint();
      else if (ui.pause_sel == 3) {
        ui.game.coach_on = !ui.game.coach_on;
        persist_all();
        draw_pause();
      } else if (ui.pause_sel == 4) try_resign();
      else {
        persist_all();
        go_menu();
      }
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_SCORES) {
    if (key == KEY_LEFT || key == KEY_PREV || key == KEY_PREV2) {
      ui.score_tab = (ui.score_tab + N_DIFF - 1) % N_DIFF;
      draw_scores();
      return 1;
    }
    if (key == KEY_RIGHT || key == KEY_NEXT || key == KEY_NEXT2) {
      ui.score_tab = (ui.score_tab + 1) % N_DIFF;
      draw_scores();
      return 1;
    }
    if (key == KEY_BACK) {
      go_menu();
      return 1;
    }
    return 1;
  }
  if (ui.screen == SCR_RULES) {
    if (key == KEY_BACK) {
      if (ui.rules_from == SCR_LEARN) go_learn();
      else go_menu();
      return 1;
    }
  }
  if (ui.screen == SCR_OVER || ui.screen == SCR_STATS) {
    if (key == KEY_BACK) {
      go_menu();
      return 1;
    }
  }
  return 0;
}

static int handle_pointer_up(int x, int y) {
  int i;
  if (ui.screen == SCR_SPLASH) {
    splash_finish();
    return 1;
  }
  if (ui.screen == SCR_MENU) {
    layout_menu();
    for (i = 0; i < ui.n_menu; i++) {
      if (hit(&ui.menu_btn[i], x, y)) {
        ui.menu_sel = i;
        activate_menu(i);
        return 1;
      }
    }
    return 1;
  }
  if (ui.screen == SCR_DIFF) {
    if (hit(&ui.color_btn[0], x, y)) {
      ui.play_as = SIDE_RED;
      draw_diff();
      return 1;
    }
    if (hit(&ui.color_btn[1], x, y)) {
      ui.play_as = SIDE_BLACK;
      draw_diff();
      return 1;
    }
    for (i = 0; i < N_DIFF; i++) {
      if (hit(&ui.diff_btn[i], x, y)) {
        ui.diff_sel = i;
        request_new(MODE_AI, i, ui.play_as);
        return 1;
      }
    }
    if (hit(&ui.diff_back, x, y)) go_menu();
    return 1;
  }
  if (ui.screen == SCR_PLAY) {
    play_tap(x, y);
    return 1;
  }
  if (ui.screen == SCR_DRILL) {
    drill_tap(x, y);
    return 1;
  }
  if (ui.screen == SCR_LEARN) {
    if (hit(&ui.learn_btn[0], x, y)) {
      ui.drill_kind = 0;
      ui.list_sel = 0;
      ui.screen = SCR_LEARN_LIST;
      draw_learn_list();
    } else if (hit(&ui.learn_btn[1], x, y)) {
      ui.drill_kind = 1;
      ui.list_sel = 0;
      ui.screen = SCR_LEARN_LIST;
      draw_learn_list();
    } else if (hit(&ui.learn_btn[2], x, y)) {
      ui.game.coach_on = !ui.game.coach_on;
      persist_all();
      draw_learn();
    } else if (hit(&ui.learn_btn[3], x, y)) {
      ui.rules_from = SCR_LEARN;
      ui.screen = SCR_RULES;
      draw_rules();
    } else if (hit(&ui.learn_btn[4], x, y)) go_menu();
    return 1;
  }
  if (ui.screen == SCR_LEARN_LIST) {
    int i;
    for (i = 0; i < ui.n_list; i++) {
      if (hit(&ui.list_btn[i], x, y)) {
        start_drill(ui.drill_kind, i);
        return 1;
      }
    }
    go_learn();
    return 1;
  }
  if (ui.screen == SCR_REVIEW) {
    if (hit(&ui.review_btn[0], x, y)) {
      if (ui.review_i > 0) ui.review_i--;
      review_show_ply(ui.review[ui.review_i].ply);
      draw_review();
    } else if (hit(&ui.review_btn[1], x, y)) {
      if (ui.review_i + 1 < ui.review_n) ui.review_i++;
      review_show_ply(ui.review[ui.review_i].ply);
      draw_review();
    } else {
      restore_final_board();
      ui.screen = SCR_OVER;
      draw_over();
    }
    return 1;
  }
  if (ui.screen == SCR_PAUSE) {
    if (hit(&ui.pause_btn[0], x, y)) {
      ui.screen = SCR_PLAY;
      draw_play();
    } else if (hit(&ui.pause_btn[1], x, y)) do_undo();
    else if (hit(&ui.pause_btn[2], x, y)) do_hint();
    else if (hit(&ui.pause_btn[3], x, y)) {
      ui.game.coach_on = !ui.game.coach_on;
      persist_all();
      draw_pause();
    } else if (hit(&ui.pause_btn[4], x, y)) try_resign();
    else if (hit(&ui.pause_btn[5], x, y)) {
      persist_all();
      go_menu();
    }
    return 1;
  }
  if (ui.screen == SCR_OVER) {
    if (hit(&ui.over_btn[0], x, y)) {
      start_new(ui.game.mode, ui.game.difficulty, ui.game.player_side);
    } else if (hit(&ui.over_btn[1], x, y)) {
      open_review();
    } else if (hit(&ui.over_btn[2], x, y)) {
      if (ui.game.mode == MODE_HOTSEAT) {
        start_new(MODE_HOTSEAT, ui.game.difficulty, SIDE_RED);
      } else {
        ui.screen = SCR_DIFF;
        ui.diff_sel = ui.game.difficulty;
        ui.play_as = ui.game.player_side;
        draw_screen();
      }
    } else if (hit(&ui.over_btn[3], x, y)) {
      ui.screen = SCR_SCORES;
      ui.score_tab = ui.game.difficulty;
      draw_screen();
    } else if (hit(&ui.over_btn[4], x, y)) go_menu();
    return 1;
  }
  if (ui.screen == SCR_SCORES) {
    if (hit(&ui.scores_back, x, y)) {
      go_menu();
      return 1;
    }
    if (x < ui.sw / 3) {
      ui.score_tab = (ui.score_tab + N_DIFF - 1) % N_DIFF;
      draw_scores();
    } else if (x > 2 * ui.sw / 3) {
      ui.score_tab = (ui.score_tab + 1) % N_DIFF;
      draw_scores();
    }
    return 1;
  }
  if (ui.screen == SCR_STATS) {
    if (hit(&ui.stats_reset, x, y)) {
      Dialog(ICON_QUESTION, APP_DISPLAY_NAME,
             "Clear high scores and statistics?", "Reset", "Cancel", reset_cb);
      return 1;
    }
    if (hit(&ui.stats_back, x, y)) go_menu();
    return 1;
  }
  if (ui.screen == SCR_RULES) {
    if (hit(&ui.rules_back, x, y) || y < ui.sh - 96) {
      if (ui.rules_from == SCR_LEARN) go_learn();
      else go_menu();
    }
    return 1;
  }
  return 0;
}

static int main_handler(int type, int par1, int par2) {
  if (type == EVT_INIT) {
    memset(&ui, 0, sizeof(ui));
    ui.sw = ScreenWidth();
    ui.sh = ScreenHeight();
    clear_sel();
    ui.play_as = SIDE_RED;
    SetOrientation(0);
    ui.font_title = OpenFont(DEFAULTFONTB, FONT_TITLE, 1);
    if (!ui.font_title) ui.font_title = OpenFont(DEFAULTFONT, FONT_TITLE, 1);
    ui.font_ui = OpenFont(DEFAULTFONT, FONT_UI, 1);
    ui.font_small = OpenFont(DEFAULTFONT, FONT_SMALL, 1);
    ui.font_credit = OpenFont(DEFAULTFONT, 18, 1);
    if (!game_load_meta(&ui.game, meta_path())) ui.game.coach_on = 1;
    ui.has_save = file_exists(save_path());
    ui.diff_sel = ui.game.difficulty;
    ui.play_as = ui.game.player_side == SIDE_BLACK ? SIDE_BLACK : SIDE_RED;
    SetPanelType(0);
    init_splash_logos();
    if (!ui.font_ui) {
      Message(ICON_ERROR, APP_DISPLAY_NAME, "Could not open fonts", 4000);
      go_menu();
    } else {
      ui.splash = 1;
      ui.splash_phase = 0;
      ui.screen = SCR_SPLASH;
      draw_splash();
      SetHardTimer(SPLASH_TIMER_NAME, splash_timer, SPLASH_BRAND_MS);
    }
    return 0;
  }

  if (type == EVT_SHOW) {
    draw_screen();
    return 0;
  }

  if (type == EVT_ORIENTATION) {
    ui.sw = ScreenWidth();
    ui.sh = ScreenHeight();
    draw_screen();
    return 0;
  }

  if (type == EVT_KEYPRESS) {
    handle_key(par1);
    return 0;
  }

  if (type == EVT_POINTERUP) {
    handle_pointer_up(par1, par2);
    return 0;
  }

  if (type == EVT_EXIT) {
    persist_all();
    return 0;
  }
  return 0;
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  InkViewMain(main_handler);
  return 0;
}

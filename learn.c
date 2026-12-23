#include "learn.h"

#include <stdio.h>
#include <string.h>

static const LearnItem LESSONS[N_LESSONS] = {
  {
    "1  ·  Man move",
    "Tap a red man, then a highlighted square. Men walk one step diagonally forward.",
    "Red men move toward the top of the board.",
    "Move a red man one step forward.",
    GOAL_ANY, 2,
    {{5, 2, SQ_RED}, {0, 1, SQ_BLACK}}
  },
  {
    "2  ·  Must jump",
    "A jump is waiting. Jumping is mandatory — a quiet step is not allowed.",
    "Jump over the black man onto the empty square beyond.",
    "You must jump when a jump exists.",
    GOAL_CAPTURE, 3,
    {{4, 3, SQ_RED}, {5, 0, SQ_RED}, {3, 4, SQ_BLACK}}
  },
  {
    "3  ·  Double jump",
    "Keep jumping with the same man while another jump is open.",
    "After the first jump, take the second black man as well.",
    "Finish the double jump with the same piece.",
    GOAL_MULTI, 3,
    {{5, 2, SQ_RED}, {4, 3, SQ_BLACK}, {2, 5, SQ_BLACK}}
  },
  {
    "4  ·  Crown and stop",
    "Jump onto the last rank. The man becomes a king and the turn ends.",
    "Land on the back row. Do not look for another jump after crowning.",
    "Crown by jumping onto the last rank.",
    GOAL_CROWN, 3,
    {{2, 3, SQ_RED}, {1, 4, SQ_BLACK}, {1, 6, SQ_BLACK}}
  },
  {
    "5  ·  King move",
    "A king walks one square on any diagonal, including backward.",
    "Try a backward step — kings are not limited to forward moves.",
    "Move the king one square.",
    GOAL_KING_QUIET, 2,
    {{3, 4, SQ_RED_KING}, {0, 1, SQ_BLACK}}
  },
  {
    "6  ·  King jump",
    "Kings can jump backward. Men cannot.",
    "Jump the black man behind the king.",
    "Use the king to jump backward.",
    GOAL_KING_CAPTURE, 2,
    {{3, 4, SQ_RED_KING}, {4, 5, SQ_BLACK}}
  },
  {
    "7  ·  Choose the path",
    "Two double jumps share the first landing. Tap each landing to pick the path.",
    "After the first hop, choose left or right.",
    "Complete one of the two double-jump paths.",
    GOAL_FORK, 4,
    {{5, 2, SQ_RED}, {4, 3, SQ_BLACK}, {2, 3, SQ_BLACK}, {2, 5, SQ_BLACK}}
  },
  {
    "8  ·  Block to win",
    "If the opponent has no legal move, you win — even if they still have a piece.",
    "Step onto the only square their man can use.",
    "Leave Black with no legal move.",
    GOAL_BLOCK, 3,
    {{2, 7, SQ_RED}, {2, 5, SQ_RED}, {0, 7, SQ_BLACK}}
  }
};

static const LearnItem PUZZLES[N_PUZZLES] = {
  {
    "Find the jump",
    "One jump wins material. Quiet moves are illegal here.",
    "Look for a black man with an empty square behind it.",
    "Take the jump.",
    GOAL_CAPTURE, 4,
    {{5, 4, SQ_RED}, {6, 1, SQ_RED}, {4, 5, SQ_BLACK}, {1, 2, SQ_BLACK}}
  },
  {
    "Take both",
    "A double jump is on the board. Take both men.",
    "The first landing still has another jump.",
    "Play the double jump.",
    GOAL_MULTI, 4,
    {{6, 1, SQ_RED}, {5, 2, SQ_BLACK}, {3, 4, SQ_BLACK}, {0, 7, SQ_BLACK}}
  },
  {
    "Crown now",
    "Jump to the last rank and crown.",
    "The jump lands on the back row.",
    "Crown with the jump.",
    GOAL_CROWN, 3,
    {{2, 5, SQ_RED}, {1, 6, SQ_BLACK}, {7, 0, SQ_RED}}
  },
  {
    "King strikes back",
    "The king can jump a man behind it.",
    "Look backward from the king.",
    "Jump backward with the king.",
    GOAL_KING_CAPTURE, 3,
    {{4, 3, SQ_RED_KING}, {5, 4, SQ_BLACK}, {0, 1, SQ_BLACK}}
  },
  {
    "Longer jump",
    "Two jumps exist. Take the one that captures more men.",
    "One path stops after one hop. The other continues.",
    "Choose the jump that takes two men.",
    GOAL_LONGER, 4,
    {{6, 3, SQ_RED}, {5, 2, SQ_BLACK}, {5, 4, SQ_BLACK}, {3, 4, SQ_BLACK}}
  },
  {
    "Shut the door",
    "Win by leaving Black with no legal move.",
    "Occupy the only square their man can step to.",
    "Block the last black man.",
    GOAL_BLOCK, 4,
    {{2, 7, SQ_RED}, {2, 5, SQ_RED}, {6, 1, SQ_RED}, {0, 7, SQ_BLACK}}
  },
  {
    "Clear the back rank",
    "Jump, crown, and leave Black with nothing useful.",
    "The crowning jump also removes their last nearby man.",
    "Jump onto the last rank.",
    GOAL_CROWN, 3,
    {{2, 1, SQ_RED}, {1, 2, SQ_BLACK}, {5, 4, SQ_RED}}
  }
};

const LearnItem *learn_lesson(int i) {
  if (i < 0 || i >= N_LESSONS) return 0;
  return &LESSONS[i];
}

const LearnItem *learn_puzzle(int i) {
  if (i < 0 || i >= N_PUZZLES) return 0;
  return &PUZZLES[i];
}

void learn_load(Board *b, const LearnItem *it) {
  int i;
  if (!b || !it) return;
  board_clear(b);
  for (i = 0; i < it->nplace; i++) {
    int r = it->place[i][0], c = it->place[i][1];
    if (board_inb(r, c)) b->sq[r][c] = it->place[i][2];
  }
}

int learn_max_captures(const Board *b, int side) {
  Move mv[MAX_MOVES];
  int n, i, mx = 0;
  n = board_generate(b, side, mv, MAX_MOVES);
  for (i = 0; i < n; i++) {
    if (mv[i].captures > mx) mx = mv[i].captures;
  }
  return mx;
}

static int opponent_stuck(const Board *after, int side) {
  Move mv[MAX_MOVES];
  int opp = 1 - side;
  if (board_count_side(after, opp, 0, 0) == 0) return 1;
  return board_generate(after, opp, mv, MAX_MOVES) == 0;
}

int learn_success(const LearnItem *it, const Board *before, int side,
                  const Move *m, const Board *after) {
  int moved;
  if (!it || !before || !m || !after) return 0;
  moved = before->sq[m->r[0]][m->c[0]];
  switch (it->goal) {
    case GOAL_ANY:
      return m->len >= 2;
    case GOAL_CAPTURE:
      return m->captures >= 1;
    case GOAL_MULTI:
    case GOAL_FORK:
      return m->captures >= 2;
    case GOAL_CROWN:
      return m->crowned || piece_is_king(after->sq[m->r[m->len - 1]][m->c[m->len - 1]]);
    case GOAL_KING_QUIET:
      return piece_is_king(moved) && m->captures == 0;
    case GOAL_KING_CAPTURE:
      return piece_is_king(moved) && m->captures >= 1;
    case GOAL_BLOCK:
      return opponent_stuck(after, side);
    case GOAL_LONGER:
      return m->captures >= learn_max_captures(before, side) && m->captures >= 2;
    default:
      return 0;
  }
}

void coach_after_move(const Board *before, int side, const Move *played,
                      const Board *after, char *out, int n) {
  int mx, opp;
  if (!out || n <= 0) return;
  out[0] = '\0';
  if (!before || !played || !after) return;
  mx = learn_max_captures(before, side);
  opp = 1 - side;
  if (mx > played->captures) {
    snprintf(out, (size_t)n, "A longer jump was available (%d men).", mx);
    return;
  }
  if (board_has_capture(after, opp)) {
    int lr = played->r[played->len - 1], lc = played->c[played->len - 1];
    Move omv[MAX_MOVES];
    int on = board_generate(after, opp, omv, MAX_MOVES), k, hung = 0;
    for (k = 0; k < on; k++) {
      int c;
      for (c = 0; c < omv[k].captures; c++) {
        if (omv[k].cap_r[c] == lr && omv[k].cap_c[c] == lc) hung = 1;
      }
    }
    if (hung)
      snprintf(out, (size_t)n, "That piece can be jumped next.");
    else
      snprintf(out, (size_t)n, "They can jump now.");
    return;
  }
  if (played->crowned) {
    snprintf(out, (size_t)n, "Crowned. The turn ends on the last rank.");
    return;
  }
  if (played->captures >= 2) {
    snprintf(out, (size_t)n, "Good — you kept jumping.");
    return;
  }
  if (played->captures == 1) {
    snprintf(out, (size_t)n, "Good jump.");
    return;
  }
}

void coach_hint_text(const Board *b, int side, const Move *m, char *out, int n) {
  char mv[40];
  if (!out || n <= 0) return;
  out[0] = '\0';
  if (!m) return;
  move_format(m, mv, (int)sizeof(mv));
  if (m->captures >= 2)
    snprintf(out, (size_t)n, "Hint %s — keep jumping.", mv);
  else if (m->captures == 1)
    snprintf(out, (size_t)n, "Hint %s — take the jump.", mv);
  else if (m->crowned)
    snprintf(out, (size_t)n, "Hint %s — crown on the last rank.", mv);
  else if (b && board_has_capture(b, side))
    snprintf(out, (size_t)n, "Hint %s — a jump is mandatory.", mv);
  else
    snprintf(out, (size_t)n, "Hint %s — this keeps the position solid.", mv);
}

static void add_review(ReviewItem *out, int *n, int max, int ply, const char *text) {
  if (*n >= max) return;
  out[*n].ply = ply;
  snprintf(out[*n].text, sizeof(out[*n].text), "%s", text);
  (*n)++;
}

int review_collect(const Board *start, int player_side,
                   const Move *log, int nlog,
                   ReviewItem *out, int max) {
  Board b;
  int i, n = 0, side;
  if (!start || !log || !out || max <= 0) return 0;
  board_copy(&b, start);
  side = SIDE_RED;
  for (i = 0; i < nlog; i++) {
    Board after;
    char msg[80];
    if (side == player_side) {
      board_copy(&after, &b);
      board_apply(&after, &log[i]);
      coach_after_move(&b, side, &log[i], &after, msg, (int)sizeof(msg));
      if (msg[0] && (strstr(msg, "longer") || strstr(msg, "jump") ||
                     strstr(msg, "jumped")))
        add_review(out, &n, max, i, msg);
      else if (log[i].crowned)
        add_review(out, &n, max, i, "You crowned a man.");
      else if (log[i].captures >= 2)
        add_review(out, &n, max, i, "Strong multi-jump.");
    }
    board_apply(&b, &log[i]);
    side = 1 - side;
  }
  if (n == 0 && nlog > 0)
    add_review(out, &n, max, nlog - 1, "No major slip stood out. Review the last move.");
  return n;
}

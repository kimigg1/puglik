static int marks[2][3], placed[2], turn = 1;
static int level = 0, cell, side;
static unsigned char walls[81];
static uint32_t heart_until;

static void mark_cell(int i, int who)
{
    int n = who - 1;
    if (placed[n] >= 3)
        board[marks[n][placed[n] % 3]] = 0;
    marks[n][placed[n] % 3] = i;
    placed[n]++;
    board[i] = who;
}
static void restart_xo(void)
{
    memset(board, 0, sizeof board);
    memset(placed, 0, sizeof placed);
    turn = 1;
    grid_done = false;
}
static void xo(void)
{
    for (int i = 0; i < 9; i++) {
        int who = board[i];
        bool fading = who && placed[who - 1] >= 3 && marks[who - 1][placed[who - 1] % 3] == i;
        btn(!who       ? " "
            : who == 1 ? (fading ? "x" : "X")
                       : (fading ? "o" : "O"),
            133 + i % 3 * 68, 121 + i / 3 * 68, 63, 63, CELL + i, who == 1);
    }
    text(grid_done ? (turn == 1 ? "Выиграл X" : "Выиграл O") : (turn == 1 ? "Ход X" : "Ход O"), 321, 210, FG,
         false);
    pair(together ? "С другом" : "С Пугликом", "Заново", 354, TOGETHER, RESET);
}
static void maze_setup(void)
{
    side = 4 + level;
    cell = 212 / side;
    bool seen[81] = {true};
    int path[81] = {0}, depth = 0;
    memset(walls, 15, sizeof walls);
    const int delta[] = {-side, 1, side, -1};
    while (depth >= 0) {
        int at = path[depth], choices[4], n = 0;
        for (int i = 0; i < 4; i++) {
            int next = at + delta[i];
            if (next < 0 || next >= side * side || (i == 1 && at % side == side - 1) ||
                (i == 3 && at % side == 0) || seen[next])
                continue;
            choices[n++] = i;
        }
        if (!n) {
            depth--;
            continue;
        }
        int d = choices[esp_random() % n], next = at + delta[d];
        walls[at] &= ~(1 << d);
        walls[next] &= ~(1 << ((d + 2) % 4));
        path[++depth] = next;
        seen[next] = true;
    }
    for (int i = 0; i < side * side; i++) {
        int x = 127 + i % side * cell, y = 118 + i / side * cell;
        if (walls[i] & 1)
            box(root, x, y, cell + 2, 2, 1, MUTED);
        if (walls[i] & 8)
            box(root, x, y, 2, cell + 2, 1, MUTED);
    }
    int w = cell * side;
    box(root, 127 + w, 118, 2, w, 1, MUTED);
    box(root, 127, 118 + w, w + 2, 2, 1, MUTED);
    bx = by = cell * .5f;
    box(root, 127 + w - cell / 2 - 8, 118 + w - cell / 2 - 8, 16, 16, 8, MINT);
    ball = box(root, 121 + bx, 112 + by, 12, 12, 6, PINK);
    char t[70];
    snprintf(t, sizeof t, "Поле %d x %d   /   Ещё", side, side);
    center(t, 348, RETRY, false);
}
static void maze_step(void)
{
    int idx = (int)by / cell * side + (int)bx / cell;
    int x0 = idx % side * cell, y0 = idx / side * cell;
    float x = bx + LV_CLAMP(-4.f, app.pet.ax * 5, 4.f), y = by + LV_CLAMP(-4.f, app.pet.ay * 5, 4.f);
    if (walls[idx] & 8)
        x = fmaxf(x, x0 + 7);
    if (walls[idx] & 2)
        x = fminf(x, x0 + cell - 6);
    if (walls[idx] & 1)
        y = fmaxf(y, y0 + 7);
    if (walls[idx] & 4)
        y = fminf(y, y0 + cell - 6);
    if ((int)x / cell != idx % side && (int)y / cell != idx / side)
        y = by;
    bx = LV_CLAMP(7.f, x, side * cell - 6.f);
    by = LV_CLAMP(7.f, y, side * cell - 6.f);
    lv_obj_set_pos(ball, 121 + bx, 112 + by);
    if (idx == side * side - 1) {
        level = (level + 1) % 4;
        care(2, 12);
        chirp(980);
        rebuild = true;
    }
}
static void new_target(void)
{
    marble_x = 115 + esp_random() % 235;
    marble_y = 136 + esp_random() % 160;
    lv_obj_set_pos(mark, marble_x - 12, marble_y - 10);
    heart_until = now_ms() + LV_MAX(2400, 8200 - 220 * LV_MIN(score, 25));
}
static void hearts_start(void)
{
    bx = 233;
    by = 223;
    static const char *shape[] = {"01100110", "11111111", "11111111", "01111110", "00111100", "00011000"};
    mark = box(root, 100, 150, 24, 18, 0, 0);
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 8; x++)
            if (shape[y][x] == '1')
                box(mark, x * 3, y * 3, 3, 3, 0, PINK);
    ball = box(root, 224, 214, 18, 18, 9, MINT);
    detail = text("", 355, 280, FG, false);
    new_target();
}
static void hearts_step(uint32_t now)
{
    bx += app.pet.ax * 5;
    by += app.pet.ay * 5;
    float x = bx - 233, y = by - 225;
    if (x * x + y * y > 158 * 158 || due(now, heart_until)) {
        score = 0;
        bx = 233;
        by = 223;
        chirp(300);
        new_target();
    } else if (fabsf(bx - marble_x) < 20 && fabsf(by - marble_y) < 20) {
        score++;
        care(2, 3);
        chirp(960);
        new_target();
    }
    lv_obj_set_pos(ball, bx - 9, by - 9);
    char s[80];
    snprintf(s, sizeof s, "%d сердец   /   %u с", score, remain(heart_until));
    set(detail, s);
}

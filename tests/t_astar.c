/* t_astar.c - 1.8.0 A* routes ([Game] PathAStar): the search on made-up fields, and the field it leaves for the
 * game's readers (the walk down from the goal, FUN_00472392; the give-up rule, FUN_00472227; the nearest reached
 * cell when there is no route, FUN_0047265d). */

static short t_asField[6400];
static BYTE t_asHeight[6400], t_asDelay[6400];
#define T_AS(x, y) ((y) * 80 + (x))

static void t_as_clear(void)
{
	memset(t_asField, 0, sizeof t_asField); memset(t_asHeight, 0, sizeof t_asHeight); memset(t_asDelay, 0, sizeof t_asDelay);
}

// The game's walk down the field from the goal (FUN_00472392, without its tie-break on direction): the smallest
// non-zero neighbour below the current value, heights within 1. Returns the steps to the start (value 1), or -1.
static int t_as_walk(int s, int t, int *cells)
{
	static const int dx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, dy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
	int c = t, n = 0;
	while (c != s) {
		if (n > 6400) return -1;
		int best = -1, v = t_asField[c];
		for (int d = 0; d < 8; d++) {
			int x = c % 80 + dx[d], y = c / 80 + dy[d];
			if (x < 0 || x > 79 || y < 0 || y > 79) continue;
			int w = T_AS(x, y), f = t_asField[w];
			if (f && f < v && abs((int)t_asHeight[w] - (int)t_asHeight[c]) <= 1) { v = f; best = w; }
		}
		if (best < 0) return -1;
		if (cells) cells[n] = best;
		n++;
		c = best;
	}
	return n;
}

TEST(astar_open_field_goes_straight_and_numbers_the_route)
{
	t_as_clear();
	int s = T_AS(10, 10), t = T_AS(20, 10);
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 1);
	CHECK_EQ(g_asLastLen, 10); CHECK_EQ(g_asLastCost, 10);
	CHECK_EQ(t_asField[s], 1); CHECK_EQ(t_asField[t], 11);   // the game's units: 1 a step
	for (int x = 11; x <= 20; x++) CHECK_EQ(t_asField[T_AS(x, 10)], x - 9);   // straight along the row (ties: straight)
	int on = 0;
	for (int c = 0; c < 6400; c++) if (t_asField[c]) on++;
	CHECK_EQ(on, 11);   // only the route is written
	CHECK_EQ(t_as_walk(s, t, NULL), 10);
}

TEST(astar_goes_through_the_gap_and_the_walk_down_follows_it)
{
	t_as_clear();
	for (int y = 0; y < 80; y++) if (y != 40) t_asField[T_AS(30, y)] = 999;   // a wall, one gap at y 40
	int s = T_AS(20, 20), t = T_AS(40, 20);
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 1);
	CHECK_EQ(t_asField[T_AS(30, 40)] > 0 && t_asField[T_AS(30, 40)] < 999, 1);   // through the gap
	// the shortest way at 1 a step: 20 down to the gap's row and 20 back up, diagonals included
	CHECK_EQ(g_asLastCost, 40);
	static int cells[6400];
	int n = t_as_walk(s, t, cells);
	CHECK_EQ(n, g_asLastLen);   // the game's walk down takes exactly the route
	for (int k = 1; k < n; k++) CHECK(t_asField[cells[k]] < t_asField[cells[k - 1]]);
	CHECK_EQ(cells[n - 1], s);
}

TEST(astar_counts_slow_ground_as_the_game_does)
{
	t_as_clear();
	for (int y = 0; y < 80; y++) t_asDelay[T_AS(30, y)] = 100;   // a slow column all the way: it must be crossed
	int s = T_AS(25, 40), t = T_AS(35, 40);
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 1);
	CHECK_EQ(g_asLastCost, 10 + 100);   // 10 steps, one of them onto a slow cell
	CHECK_EQ(t_asField[t], 1 + 110);
	CHECK_EQ(t_as_walk(s, t, NULL), 10);
	// with a gap in it, the way round is taken when it is cheaper
	t_as_clear();
	for (int y = 0; y < 80; y++) if (y != 44) t_asDelay[T_AS(30, y)] = 100;
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 1);
	CHECK_EQ(g_asLastCost, 10);   // 4 rows down and back fit in 10 steps with diagonals: no extra cost at all
	CHECK(t_asField[T_AS(30, 44)] > 0);
}

TEST(astar_keeps_to_the_height_rule)
{
	t_as_clear();
	for (int y = 0; y < 80; y++) for (int x = 30; x < 80; x++) t_asHeight[T_AS(x, y)] = 2;   // a cliff of 2 at x 30
	for (int x = 30; x < 80; x++) t_asHeight[T_AS(x, 60)] = 1, t_asHeight[T_AS(x, 61)] = 1;  // a ramp at rows 60-61
	t_asHeight[T_AS(29, 60)] = 0;
	int s = T_AS(20, 40), t = T_AS(40, 40);
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 1);
	static int cells[6400];
	int n = t_as_walk(s, t, cells);
	CHECK_EQ(n, g_asLastLen);
	int prev = t;
	for (int k = 0; k < n; k++) { CHECK(abs((int)t_asHeight[cells[k]] - (int)t_asHeight[prev]) <= 1); prev = cells[k]; }
	CHECK(t_asField[T_AS(30, 60)] || t_asField[T_AS(30, 61)]);   // up the ramp
}

TEST(astar_without_a_route_numbers_every_reached_cell)
{
	t_as_clear();
	for (int y = 0; y < 80; y++) t_asField[T_AS(30, y)] = 999;   // a wall with no gap
	int s = T_AS(20, 40), t = T_AS(40, 40);
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 0);
	CHECK_EQ(t_asField[s], 1);
	CHECK_EQ(t_asField[t], 0);                    // the goal not reached
	CHECK_EQ(t_asField[T_AS(29, 40)], 10);        // 9 steps from the start: 1 + 9
	CHECK_EQ(t_asField[T_AS(0, 0)], 41);          // every reached cell, by its cost (40 steps)
	CHECK_EQ(t_asField[T_AS(31, 40)], 0);         // nothing past the wall
	CHECK_EQ(t_asField[T_AS(30, 40)], 999);       // the markers are kept
	CHECK_EQ(t_as_walk(s, T_AS(29, 40), NULL), 9);   // FUN_0047265d's cell can be walked down from
}

TEST(astar_keeps_the_field_under_the_markers)
{
	t_as_clear();
	for (int y = 0; y < 80; y++) for (int x = 21; x < 40; x++) t_asDelay[T_AS(x, y)] = 100;   // 19 slow columns, no way round
	int s = T_AS(20, 40), t = T_AS(40, 40);
	// a route found, but its cost (20 steps + 19 x 100) can't be written under the markers: as in the game, where
	// the goal went over 0x3e5, it reads as none (the walk down finds nothing, FUN_0047265d picks a reached cell)
	CHECK_EQ(astar_field(t_asField, t_asHeight, t_asDelay, s, t), 0);
	CHECK_EQ(g_asLastCost, 20 + 1900);
	CHECK_EQ(t_asField[t], 0);
	for (int c = 0; c < 6400; c++) CHECK(t_asField[c] >= 0 && t_asField[c] <= 997);
	CHECK_EQ(t_asField[T_AS(21, 40)], 102);    // reached cells keep their cost
	CHECK_EQ(t_as_walk(s, T_AS(21, 40), NULL), 1);
}

// The cheapest cost at the game's own rules, the slow way (Dijkstra over every cell), to check A* against.
static int t_as_dijkstra(int s, int t)
{
	static int d[6400]; static BYTE done[6400];
	static const int dx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, dy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
	for (int c = 0; c < 6400; c++) d[c] = 0x7fffffff, done[c] = 0;
	d[s] = 0;
	for (;;) {
		int u = -1;
		for (int c = 0; c < 6400; c++) if (!done[c] && d[c] != 0x7fffffff && (u < 0 || d[c] < d[u])) u = c;
		if (u < 0) return -1;
		if (u == t) return d[t];
		done[u] = 1;
		for (int k = 0; k < 8; k++) {
			int x = u % 80 + dx[k], y = u / 80 + dy[k];
			if (x < 0 || x > 79 || y < 0 || y > 79) continue;
			int v = T_AS(x, y);
			if (t_asField[v] || abs((int)t_asHeight[v] - (int)t_asHeight[u]) > 1) continue;
			if (d[u] + 1 + t_asDelay[v] < d[v]) d[v] = d[u] + 1 + t_asDelay[v];
		}
	}
}

TEST(astar_finds_the_cheapest_route_on_random_fields)   // (the heap kept its keys: a cell made cheaper later)
{
	unsigned r = 12345;
	int routes = 0;
#define T_RND() (r = r * 1103515245u + 12345u, (r >> 16) & 0x7fff)
	for (int run = 0; run < 12; run++) {
		t_as_clear();
		for (int c = 0; c < 6400; c++) {
			int k = T_RND() % 100;
			if (k < 18) t_asField[c] = 999;
			else if (k < 30) t_asDelay[c] = (BYTE)(4 + T_RND() % 9);   // 4-12, as around the game's slow cells
			else if (k < 33) t_asDelay[c] = 100;
			t_asHeight[c] = (BYTE)(T_RND() % 100 < 8 ? 2 : (c / 80) / 30);
		}
		int sx = 2 + T_RND() % 10, sy = 2 + T_RND() % 76, tx = 68 + T_RND() % 10, ty = 2 + T_RND() % 76;
		int s = T_AS(sx, sy), t = T_AS(tx, ty);
		t_asField[s] = 0; t_asField[t] = 0;
		int want = t_as_dijkstra(s, t);
		static short keep[6400];
		memcpy(keep, t_asField, sizeof keep);
		int got = astar_field(t_asField, t_asHeight, t_asDelay, s, t);
		if (want < 0) { CHECK_EQ(got, 0); CHECK_EQ(g_asLastCost, -1); continue; }
		routes++;
		CHECK_EQ(g_asLastCost, want);   // A* at the game's cost = the cheapest there is
		if (got) {
			CHECK_EQ(t_asField[t], 1 + want);
			CHECK_EQ(t_as_walk(s, t, NULL), g_asLastLen);   // and the game's walk down follows it
		}
	}
	CHECK(routes >= 8);   // (most of the fields have one)
#undef T_RND
}

TEST(hooks_astar_routes)   // [Game] PathAStar: hooked as shipped, decided at a battle's start, single player only
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "A* routes on"), 1);
	free(log);
	CHECK(o_route_search != NULL);
	int mp = *(int *)0x00553030;
	g_fixAStar = TRUE;
	*(int *)0x00553030 = 0; battle_reset(); CHECK(g_aStarOn);
	*(int *)0x00553030 = 1; battle_reset(); CHECK(!g_aStarOn);
	*(int *)0x00553030 = 0; g_fixAStar = FALSE; battle_reset(); CHECK(!g_aStarOn);
	*(int *)0x00553030 = mp;
	t_unmap_game();
}

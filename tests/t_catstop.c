/* t_catstop.c - 1.8.0 catapults stop near a taken firing spot ([Game] CatapultStop): a walking catapult within 4
 * cells of its goal, where another engine of its side or a standing friend already is, takes its own cell as its
 * goal (the mover then arrives) instead of sidestepping back and forth. Our own code. Included from tests.c. */

static BYTE *t_cs_engine(int i, int side, int type, int x, int y, int gx, int gy, int state)
{
	BYTE *f = t_unit(i, side, x, y, 10 + i);
	f[0x12] = (BYTE)type; f[0x31] = (BYTE)state;
	FIG_S(i, 0x24) = (short)gx; FIG_S(i, 0x26) = (short)gy;
	return f;
}
static void t_cs_start(BOOL on)   // the switch as a battle's start takes it, the game's own mover behind the hook
{
	g_fixGroupSpeed = g_fixChokeWait = FALSE;
	g_fixCatStop = on;
	o_mover = t_gs_mover;
	battle_reset();
	g_fixJitter = FALSE;
	g_bcatStops = 0;
}
static int t_cs_move(int me)   // one call of the mover for me; how many stops it made
{
	FIG_CUR = me;
	int before = g_bcatStops;
	h_mover(0);
	return g_bcatStops - before;
}

TEST(catapult_stops_beside_an_engine_on_its_spot)   // U. N. Owen's siege: fig 45 parked on 32,63, fig 47 came last
{
	t_cs_start(TRUE);
	t_cs_engine(1, 4, 7, 32, 66, 32, 63, 10);    // walking, 3 cells off
	t_cs_engine(2, 4, 7, 32, 63, 32, 63, 0x0b);  // arrived on the spot
	CHECK_EQ(t_cs_move(1), 1);
	CHECK_EQ(FIG_S(1, 0x24), 32); CHECK_EQ(FIG_S(1, 0x26), 66);   // its goal is where it is
	CHECK_EQ(t_calls, 1);                        // and the game's mover ran (it arrives there)
	CHECK_EQ(t_gsSeenState, 10);
	CHECK_EQ(t_cs_move(1), 0);                   // there already: nothing more
	g_fixCatStop = FALSE;
}

TEST(catapult_stops_beside_an_engine_next_to_its_spot)   // the other engine's 3 x 3 covers part of the spot
{
	t_cs_start(TRUE);
	t_cs_engine(1, 4, 7, 32, 67, 32, 63, 10);    // 4 cells off
	t_cs_engine(2, 4, 7, 34, 62, 34, 62, 0x0c);  // shooting, its cells 33-35,61-63
	CHECK_EQ(t_cs_move(1), 1);
	g_fixCatStop = FALSE;
}

TEST(catapult_stops_beside_a_standing_friend_on_its_spot)
{
	t_cs_start(TRUE);
	t_cs_engine(1, 4, 7, 32, 66, 32, 63, 10);
	t_unit(3, 4, 31, 62, 2);                     // an idle swordsman on one of the spot's cells
	CHECK_EQ(t_cs_move(1), 1);
	g_fixCatStop = FALSE;
}

TEST(catapult_walks_on_when_it_should)
{
	t_cs_start(TRUE);
	t_cs_engine(2, 4, 7, 32, 63, 32, 63, 0x0b);
	t_cs_engine(1, 4, 7, 32, 68, 32, 63, 10);    // 5 cells off: still on its way
	CHECK_EQ(t_cs_move(1), 0);
	CHECK_EQ(FIG_S(1, 0x26), 63);
	t_cs_engine(2, 4, 7, 32, 63, 34, 63, 10);    // the other engine only passing through
	t_cs_engine(1, 4, 7, 32, 66, 32, 63, 10);
	CHECK_EQ(t_cs_move(1), 0);
	t_cs_engine(2, 1, 7, 32, 63, 32, 63, 0x0b);  // an enemy engine (not its side's spot to share)
	CHECK_EQ(t_cs_move(1), 0);
	memset(FIG(2), 0, 0x1b0); BCELL(32, 63)[5] = 0;
	t_unit(3, 4, 31, 62, 2); FIG(3)[0x31] = ST_MARCH;   // a friend walking over the spot
	CHECK_EQ(t_cs_move(1), 0);
	memset(FIG(3), 0, 0x1b0); BCELL(31, 62)[5] = 0;
	t_unit(3, 1, 31, 62, 2);                     // an enemy standing there
	CHECK_EQ(t_cs_move(1), 0);
	memset(FIG(3), 0, 0x1b0); BCELL(31, 62)[5] = 0;
	CHECK_EQ(t_cs_move(1), 0);                   // the spot free
	CHECK_EQ(FIG_S(1, 0x24), 32); CHECK_EQ(FIG_S(1, 0x26), 63);
	g_fixCatStop = FALSE;
}

TEST(catapult_stop_only_for_catapults)   // rams and towers must reach the gate or the wall
{
	t_cs_start(TRUE);
	t_cs_engine(2, 4, 7, 32, 63, 32, 63, 0x0b);
	t_cs_engine(1, 4, 9, 32, 66, 32, 63, 10);    // a ram
	CHECK_EQ(t_cs_move(1), 0);
	t_cs_engine(1, 4, 8, 32, 66, 32, 63, 10);    // a siege tower
	CHECK_EQ(t_cs_move(1), 0);
	t_cs_engine(1, 4, 7, 32, 66, 32, 63, 1);     // a catapult waiting (not walking)
	CHECK_EQ(t_cs_move(1), 0);
	g_fixCatStop = FALSE;
}

TEST(catapult_stop_off_and_in_multiplayer)
{
	t_cs_start(FALSE);
	t_cs_engine(2, 4, 7, 32, 63, 32, 63, 0x0b);
	t_cs_engine(1, 4, 7, 32, 66, 32, 63, 10);
	CHECK_EQ(t_cs_move(1), 0);
	int mp = *(int *)0x00553030;
	t_cs_start(TRUE);
	*(int *)0x00553030 = 1;
	CHECK_EQ(t_cs_move(1), 0);
	*(int *)0x00553030 = mp;
	CHECK_EQ(t_cs_move(1), 1);
	g_fixCatStop = FALSE;
}

TEST(hooks_catapult_stop)   // [Game] CatapultStop: on as shipped, hooks the mover on its own
{
	BOOL on;
	char *log = t_install_with(0, "[Game]\r\nJitterFix=0\r\nGroupSpeed=0\r\nChokeWait=0\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "catapult stop on"), 1);
	free(log);
	CHECK(g_fixCatStop);
	CHECK(o_mover != NULL);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nCatapultStop=0\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "catapult stop off"), 1);
	free(log);
	CHECK(!g_fixCatStop);
	t_unmap_game();
}

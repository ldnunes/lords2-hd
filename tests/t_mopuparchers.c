/* t_mopuparchers.c - tier 2: Mop-Up keeps your archers shooting ([Game] MopUpArchers) on a made-up battlefield: Mop-Up
 * leaves ranged units as they were, a chasing one stops with an enemy in range, an idle one walks up when none is,
 * and the computer's own charge is left alone. Our own code. Included by tests.c. */

/* the game's Mop-Up (FUN_0047a76d): every unit of the side below siege engines hunts, its group marked */
static void __cdecl t_game_mopup(unsigned side)
{
	t_calls++;
	for (int i = 1; i < 0x51; i++)
		if (FIG(i)[0x2c] == side && FIG(i)[0x12] < 7) { GROUP_HUNTING(FIG_S(i, 0x178)) = 1; FIG(i)[0x31] = ST_CHASE; }
}
/* an idle archer with a range of 8 cells */
static BYTE *t_mua_archer(int i, int side, int x, int y, int group) { BYTE *f = t_archer(i, side, x, y, group); FIG_S(i, 0x170) = 8 * 8; return f; }
static void t_mua_on(void) { g_fixMopUpArchers = TRUE; o_mopup = t_game_mopup; g_fixEngage = FALSE; }

TEST(mopuparchers_off_is_the_games_mopup)
{
	t_unit(1, 1, 10, 40, 3);
	t_mua_archer(2, 1, 12, 40, 4);
	o_mopup = t_game_mopup;
	h_mopup(1);                                 // off, as shipped (the hook isn't even in then)
	CHECK_EQ(t_calls, 1);
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);
	CHECK_EQ(FIG(2)[0x31], ST_CHASE);           // the archers hunt too
	CHECK_EQ(g_muaSides, 0u);
	t_unit(3, 2, 15, 40, 5);                    // an enemy in range: the game's chase step all the same
	FIG_CUR = 2;
	h_chase();
	CHECK_EQ(t_calls, 2);
	CHECK_EQ(FIG(2)[0x31], ST_CHASE);
}

TEST(mopuparchers_mopup_leaves_ranged_units_as_they_were)
{
	t_mua_on();
	t_unit(1, 1, 10, 40, 3);
	t_mua_archer(2, 1, 12, 40, 4);
	t_mua_archer(3, 1, 12, 42, 4); FIG(3)[0x31] = ST_MARCH;
	t_mua_archer(4, 1, 30, 40, 5); FIG(4)[0x31] = ST_MELEE;
	t_mua_archer(10, 2, 60, 40, 6);
	h_mopup(1);
	CHECK_EQ(t_calls, 1);                       // the game's own Mop-Up ran
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);           // melee hunts as before
	CHECK_EQ(FIG(2)[0x31], ST_IDLE);            // idle archers keep shooting from where they stand
	CHECK_EQ(FIG(3)[0x31], ST_MARCH);           // marching ones go on to their place
	CHECK_EQ(FIG(4)[0x31], ST_MELEE);           // and one in a fight isn't pulled out of it
	CHECK_EQ(GROUP_HUNTING(3), 1); CHECK_EQ(GROUP_HUNTING(4), 1); CHECK_EQ(GROUP_HUNTING(5), 1);
	CHECK_EQ(FIG(10)[0x31], ST_IDLE);           // the other side: not touched
	CHECK_EQ(GROUP_HUNTING(6), 0);
	CHECK_EQ(g_muaSides, 1u << 1);
}

TEST(mopuparchers_multiplayer_is_the_games)
{
	t_mua_on();
	t_mua_archer(2, 1, 12, 40, 4);
	MP_SESSION = 1;
	h_mopup(1);
	CHECK_EQ(FIG(2)[0x31], ST_CHASE);
	CHECK_EQ(g_muaSides, 0u);
	t_unit(3, 2, 15, 40, 5);
	g_muaSides = 1u << 1;
	FIG_CUR = 2;
	h_chase();                                  // (a side marked anyway: still the game's chase in multiplayer)
	CHECK_EQ(FIG(2)[0x31], ST_CHASE);
	CHECK_EQ(t_calls, 2);
	MP_SESSION = 0;
}

TEST(mopuparchers_chasing_archer_stops_in_range)
{
	t_mua_on();
	t_mua_archer(1, 1, 10, 40, 4);
	t_unit(2, 2, 30, 40, 5);                    // 20 cells: out of range
	h_mopup(1);
	t_calls = 0;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2; FIG(1)[0x164] = 1;   // (chasing: an earlier walk up)
	FIG_CUR = 1;
	h_chase();
	CHECK_EQ(t_calls, 1);                       // walks on
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);
	t_unit_at(2, 18, 48);                       // 8 across and 8 down: inside its range box
	h_chase();
	CHECK_EQ(t_calls, 1);                       // no chase step
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);            // stands, where the game's idle handler shoots
	CHECK_EQ(FIG(1)[0x174], 0); CHECK_EQ(FIG(1)[0x164], 0);
	FIG(1)[0x31] = ST_CHASE;
	t_unit_at(2, 19, 40);                       // 9 cells: out again
	t_unit(3, 2, 14, 40, 6); FIG(3)[0x31] = ST_DYING;   // a dying one in range doesn't count
	h_chase();
	CHECK_EQ(t_calls, 2);
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);
	t_unit(4, 2, 16, 42, 7); FIG(4)[0x12] = 7;  // a siege engine does (the game's shot pick takes them)
	h_chase();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
}

TEST(mopuparchers_computer_charge_and_orders_left_alone)
{
	t_mua_on();
	t_unit(1, 1, 10, 40, 3);
	t_mua_archer(5, 2, 14, 40, 8);
	h_mopup(1);                                 // your side pressed Mop-Up
	GROUP_HUNTING(8) = 1;                       // the computer's own charge (FUN_0048c8af) marks its group
	t_calls = 0;
	FIG(5)[0x31] = ST_CHASE; FIG(5)[0x174] = 1;
	FIG_CUR = 5;
	h_chase();
	CHECK_EQ(t_calls, 1);                       // its archers chase as in the game
	CHECK_EQ(FIG(5)[0x31], ST_CHASE);
	t_mua_archer(2, 1, 12, 42, 9);              // yours, in a group not hunting (your attack order ended it)
	t_unit(6, 2, 16, 42, 10);
	FIG(2)[0x31] = ST_CHASE; FIG(2)[0x174] = 6;
	FIG_CUR = 2;
	h_chase();
	CHECK_EQ(t_calls, 2);
	CHECK_EQ(FIG(2)[0x31], ST_CHASE);
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 5;   // your melee: the game's chase
	FIG_CUR = 1;
	h_chase();
	CHECK_EQ(t_calls, 3);
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);
}

TEST(mopuparchers_idle_archer_walks_up_until_in_range)
{
	t_mua_on();
	t_mua_archer(1, 1, 10, 40, 4);
	t_unit(2, 2, 40, 40, 5);
	h_mopup(1);
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	FIG_CUR = 1;
	g_btick = 16;                               // (me + step) % 16 != 0: not its check
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	g_btick = 15;                               // its check, no enemy in range: walks up
	FIG(1)[0x174] = 9; FIG(1)[0x164] = 1;
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);
	CHECK_EQ(FIG(1)[0x174], 0); CHECK_EQ(FIG(1)[0x164], 0);   // the game's chase picks the nearest
	FIG(1)[0x31] = ST_IDLE;
	t_unit_at(2, 17, 40);                       // one in range: stays and shoots
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	t_unit_at(2, 40, 40);
	t_height(10, 40, 10, 40, 3);                // on a wall: stays put
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	t_height(10, 40, 10, 40, 0);
	GROUP_HUNTING(4) = 0;                       // not on Mop-Up (an order ended it): stays
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	GROUP_HUNTING(4) = 1;
	g_fixMopUpArchers = FALSE;                  // off: stays, as in the game
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
}

TEST(mopuparchers_archer_does_not_hunt_on_after_a_kill)
{
	// MopUpFix lets a hunter whose target falls drop it at once, so the game's search picks the next one: with
	// MopUpArchers an archer is let alone (the game drops the target and it stands, then walks up only to range)
	t_mua_on();
	t_mua_archer(1, 1, 10, 40, 4);
	t_unit(2, 2, 25, 40, 5); FIG(2)[0x31] = ST_DYING;
	t_unit(3, 2, 40, 40, 6);
	h_mopup(1);
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2;
	FIG_CUR = 1;
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 2);                 // not let go by us (the game's step does, then it stands)
	g_fixMopUpArchers = FALSE;
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 0);                 // off: MopUpFix's own let-go
}

TEST(mopuparchers_mopup_while_paused_counts)
{
	t_mua_on();
	t_mua_archer(1, 1, 10, 40, 4);
	h_mopup(1);                                 // before the battle's first step (the battle opens paused)
	battle_reset();                             // the first step's reset
	CHECK_EQ(g_muaSides, 1u << 1);
	g_muaEarly = FALSE;                         // (each battle step clears it)
	battle_reset();                             // the next battle
	CHECK_EQ(g_muaSides, 0u);
}

TEST(hooks_mopup_archers_setting)   // [Game] MopUpArchers: off as shipped (no hook, nothing in the log), on from the ini
{
	BOOL on;
	o_mopup = NULL;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "Mop-Up keeps archers"), 0);
	CHECK(!g_fixMopUpArchers);
	CHECK(o_mopup == NULL);
	free(log);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nMopUpArchers=1\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "Mop-Up keeps archers shooting on"), 1);
	CHECK(g_fixMopUpArchers);
	CHECK(o_mopup != NULL);
	free(log);
	t_unmap_game();
	g_fixMopUpArchers = FALSE; o_mopup = NULL;
}

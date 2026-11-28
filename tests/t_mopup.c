/* t_mopup.c - tier 2: Mop-Up's hunters (MopUpFix) on a made-up battlefield: surrounded enemies, the give-up
 * memory and the short wait after a failed route. Our own code. Included by tests.c. */

/* friends of `side` on the 8 cells round x,y, figures from `first` on (group 9); returns the next free figure */
static int t_ring(int first, int side, int x, int y)
{
	int i = first;
	for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) t_unit(i++, side, x + dx, y + dy, 9);
	return i;
}

TEST(mopup_pick_skips_a_surrounded_enemy)
{
	t_unit(1, 1, 10, 40, 1);
	t_unit(2, 2, 20, 40, 2);                    // nearest, 10 steps
	t_unit(3, 2, 30, 40, 3);                    // 20 steps
	CHECK_EQ(dm_pick(1), 2);
	t_ring(10, 1, 20, 40);                      // our own men on all eight cells round it: the route can't reach it
	CHECK_EQ(dm_pick(1), 3);
	FIG(10)[0x2c] = 0; BCELL(19, 39)[5] = 0;    // one cell free again
	CHECK_EQ(dm_pick(1), 2);
	t_ring(10, 2, 20, 40);                      // its own side round it: fought, a route goes on through them
	for (int i = 10; i < 18; i++) FIG(i)[0x12] = 7;   // (siege engines, so they aren't picked themselves)
	CHECK_EQ(dm_pick(1), 2);
}

TEST(mopup_pick_counts_its_own_cell_and_walls)
{
	t_unit(2, 2, 20, 40, 2);
	t_unit(3, 2, 30, 40, 3);
	t_ring(10, 1, 20, 40);
	t_unit_at(10, 50, 50);                      // the ring's first cell (19,39) taken by the hunter itself
	t_unit(1, 1, 19, 39, 1);
	CHECK_EQ(dm_pick(1), 2);                    // beside it already: free
	t_unit_at(1, 10, 40);
	t_flags(19, 39, 19, 39, FL_BLOCKED);        // the free cell a wall
	CHECK_EQ(dm_pick(1), 3);
	t_clear_flags();
	t_height(19, 39, 19, 39, 2);                // or two levels above it: no attack from there
	CHECK_EQ(dm_pick(1), 3);
	t_height(19, 39, 19, 39, 1);                // one level: fine
	CHECK_EQ(dm_pick(1), 2);
}

TEST(mopup_pick_none_when_all_are_surrounded)
{
	t_unit(1, 1, 10, 40, 1);
	t_unit(2, 2, 20, 40, 2);
	t_ring(10, 1, 20, 40);
	CHECK_EQ(dm_pick(1), 0);                    // nothing to go for: it stands until a side opens
}

TEST(mopup_give_up_memory_holds_three)
{
	g_btick = 100;
	chase_avoid_add(1, 2, 400); chase_avoid_add(1, 3, 500); chase_avoid_add(1, 4, 450);
	CHECK(chase_avoids(1, 2) && chase_avoids(1, 3) && chase_avoids(1, 4));
	CHECK(!chase_avoids(1, 5) && !chase_avoids(2, 2));    // (per unit)
	chase_avoid_add(1, 5, 600);                 // a fourth: the one that runs out first (2) makes room
	CHECK(!chase_avoids(1, 2) && chase_avoids(1, 3) && chase_avoids(1, 4) && chase_avoids(1, 5));
	chase_avoid_add(1, 4, 700);                 // the same one again: its own slot, longer
	g_btick = 650;                              // 3 (500) and 5 (600) ran out
	CHECK(!chase_avoids(1, 3) && chase_avoids(1, 4) && !chase_avoids(1, 5));
	chase_avoid_add(1, 6, 900);                 // into a run-out slot, 4 kept
	CHECK(chase_avoids(1, 4) && chase_avoids(1, 6));
	g_btick = 700;
	CHECK(!chase_avoids(1, 4) && chase_avoids(1, 6));
}

TEST(mopup_pick_skips_those_given_up_on_but_offers_them_again)
{
	t_unit(1, 1, 10, 40, 1);
	t_unit(2, 2, 14, 40, 2);
	t_unit(3, 2, 18, 40, 3);
	t_unit(4, 2, 30, 40, 4);
	g_btick = 10;
	chase_avoid_add(1, 2, 400); chase_avoid_add(1, 3, 400);
	int again = -1;
	CHECK_EQ(dm_pick_ex(1, NULL, &again), 4);  // two given up on: the third
	CHECK_EQ(again, 0);                         // (something else is left: none offered)
	chase_avoid_add(1, 4, 400);
	CHECK_EQ(dm_pick_ex(1, NULL, &again), 0);
	CHECK_EQ(again, 2);                         // all three given up on: the nearest of them again
	t_ring(10, 1, 14, 40);                      // that one surrounded now: the next
	CHECK_EQ(dm_pick_ex(1, NULL, &again), 0);
	CHECK_EQ(again, 3);
	CHECK_EQ(dm_pick(1), 0);
}

TEST(mopup_idle_hunter_goes_for_a_given_up_target_again)
{
	t_unit(1, 1, 10, 40, 3);
	t_unit(2, 2, 14, 40, 4);
	GROUP_HUNTING(3) = 1;
	g_btick = 15;                               // (me + step) % 16 == 0: its check
	chase_avoid_add(1, 2, 15 + 328);
	FIG_CUR = 1;
	g_fixEngage = FALSE;
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_CHASE);           // not 4 s of standing
	CHECK_EQ(FIG(1)[0x174], 2);
	CHECK_EQ(FIG(2)[0x175], 2);
	FIG(1)[0x31] = ST_IDLE; FIG(1)[0x174] = 0;
	g_btick = 16;                               // not its step: nothing
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	g_btick = 31; GROUP_HUNTING(3) = 0;         // not hunting: as before
	h_idle();
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
}

/* the game's chase step, its route failing: the mover's state 1, wait 100 */
static void __cdecl t_route_fails(void) { BYTE *f = FIG(FIG_CUR); t_calls++; f[0x2f] = f[0x31]; f[0x31] = ST_WAIT; f[0x30] = 100; }

TEST(mopup_hunter_waits_short_after_a_failed_route)
{
	t_unit(1, 1, 10, 40, 3);
	t_unit(2, 2, 20, 40, 4);
	GROUP_HUNTING(3) = 1;
	o_chase = t_route_fails;
	FIG_CUR = 1;
	g_btick = 1;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2;
	h_chase();
	CHECK_EQ(t_calls, 1);
	CHECK_EQ(FIG(1)[0x31], ST_WAIT);
	CHECK_EQ(FIG(1)[0x30], CHASE_SHORT_WAIT);   // ~16 steps, not ~400
	CHECK_EQ(FIG(1)[0x2f], ST_CHASE);           // then back to the chase
	CHECK_EQ(FIG(1)[0x174], 0);                 // which picks again...
	CHECK(chase_avoids(1, 2));                  // ...another one: this one is left for ~2 s
	g_btick = 1 + CHASE_FAIL_AVOID;
	CHECK(!chase_avoids(1, 2));
}

TEST(mopup_pick_skips_enemies_closed_in_together)
{
	// three enemies in a column at 20,39..41, our men on every cell round the column (the user's Squigglewood
	// battle): each has an enemy beside it, but no way in
	t_unit(1, 1, 10, 40, 1);
	t_unit(2, 2, 20, 39, 2); t_unit(3, 2, 20, 40, 2); t_unit(4, 2, 20, 41, 2);
	t_unit(5, 2, 40, 40, 5);                    // far, open
	int i = 10;
	for (int y = 38; y <= 42; y++) for (int x = 19; x <= 21; x++) if (x != 20 || y == 38 || y == 42) t_unit(i++, 1, x, y, 9);
	CHECK_EQ(dm_pick(1), 5);
	FIG(10)[0x2c] = 0; BCELL(19, 38)[5] = 0;    // a gap at a corner: in through it
	int p = dm_pick(1);
	CHECK(p >= 2 && p <= 4);
}

TEST(mopup_boxed_in_hunter_keeps_its_target)
{
	t_unit(1, 1, 10, 40, 3);
	t_unit(2, 2, 30, 40, 4);
	t_ring(10, 1, 10, 40);                      // its own men all round it (the middle of a packed army)
	GROUP_HUNTING(3) = 1;
	o_chase = t_route_fails;
	FIG_CUR = 1;
	for (int k = 1; k <= 4; k++) {
		FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2;
		h_chase();
		CHECK_EQ(FIG(1)[0x30], CHASE_SHORT_WAIT);
		CHECK_EQ(FIG(1)[0x174], 2);             // nothing wrong with the target: the same again once they move
		g_btick += 20;
	}
	CHECK(!chase_avoids(1, 2));
	FIG(10)[0x2c] = 0; BCELL(9, 39)[5] = 0;     // a way out: the failure counts against the target again
	FIG(1)[0x31] = ST_CHASE;
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 0);
}

TEST(mopup_target_hook_surrounded_only_for_hunters)
{
	t_unit(1, 1, 10, 40, 3);
	t_unit(2, 2, 20, 40, 4);
	t_ring(10, 1, 20, 40);
	FIG_CUR = 1;
	CHECK_EQ(h_target(), 2);                    // not hunting (an attack order): it would stand for good, so still that one
	GROUP_HUNTING(3) = 1;
	CHECK_EQ(h_target(), 0);                    // hunting: none (it is woken when a side opens)
	t_unit(3, 2, 30, 40, 5);
	CHECK_EQ(h_target(), 3);
}

TEST(mopup_short_wait_only_for_hunters)
{
	t_unit(1, 1, 10, 40, 3);
	t_unit(2, 2, 20, 40, 4);
	o_chase = t_route_fails;
	FIG_CUR = 1;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2;
	h_chase();                                  // not hunting (an attack order): the game's wait
	CHECK_EQ(FIG(1)[0x30], 100);
	CHECK_EQ(FIG(1)[0x174], 2);
	GROUP_HUNTING(3) = 1;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x16a] = 1; // archers: the game's
	h_chase();
	CHECK_EQ(FIG(1)[0x30], 100);
	FIG(1)[0x16a] = 0;
	g_fixMopUp = FALSE;                         // MopUpFix off: the game's
	FIG(1)[0x31] = ST_CHASE;
	h_chase();
	CHECK_EQ(FIG(1)[0x30], 100);
	g_fixMopUp = TRUE;
	MP_SESSION = 1;                             // multiplayer: the game's
	FIG(1)[0x31] = ST_CHASE;
	h_chase();
	CHECK_EQ(FIG(1)[0x30], 100);
	MP_SESSION = 0;
	FIG(1)[0x31] = ST_CHASE;
	h_chase();
	CHECK_EQ(FIG(1)[0x30], CHASE_SHORT_WAIT);
}

// tester2: verifies the claims of the research question (agreement, scale, space, heuristics).
#include "../include/dungeon.h"
#include "mini_test.h"

using namespace dungeon;

TEST_CASE("all variants == brute force on 400 random small grids", "[correctness]") {
    for (int seed = 1; seed <= 400; seed++) {
        int m = 1 + seed % 6, n = 1 + (seed / 6) % 6;
        Grid g = make_grid(m, n, 0.2 + 0.1 * (seed % 7), (uint64_t)seed);
        int expected = brute_force_health(g);
        REQUIRE_EQ(min_health_memo(g), expected);
        REQUIRE_EQ(min_health_table(g), expected);
        REQUIRE_EQ(min_health_rolling(g), expected);
        REQUIRE_EQ(min_health_table_colmajor(g), expected);
    }
}

TEST_CASE("all variants agree on large rectangular grids (sparse and dense)", "[scale]") {
    const double densities[] = {0.2, 0.5, 0.8};
    for (double d : densities) {
        Grid g = make_grid(500, 700, d, 99);
        int expected = min_health_table(g);
        REQUIRE_EQ(min_health_memo(g), expected);
        REQUIRE_EQ(min_health_rolling(g), expected);
        REQUIRE_EQ(min_health_table_colmajor(g), expected);
    }
}

TEST_CASE("extreme shapes: 1 x 5000, 5000 x 1, 2 x 3000 (deep recursion in memo)", "[scale][edge]") {
    const std::pair<int, int> shapes[] = {{1, 5000}, {5000, 1}, {2, 3000}, {3000, 2}};
    for (auto s : shapes) {
        Grid g = make_grid(s.first, s.second, 0.5, 5);
        int expected = min_health_rolling(g);
        REQUIRE_EQ(min_health_memo(g), expected);
        REQUIRE_EQ(min_health_table(g), expected);
    }
}

TEST_CASE("space claim: rolling = O(N), table and memo = O(M*N) (exact bytes)", "[space]") {
    Grid g = make_grid(300, 200, 0.5, 3);
    const size_t m = 300, n = 200, I = sizeof(int);

    reset_peak_memory();
    min_health_rolling(g);
    REQUIRE_EQ(peak_memory_bytes(), (n + 1) * I);

    reset_peak_memory();
    min_health_table(g);
    REQUIRE_EQ(peak_memory_bytes(), (m + 1) * (n + 1) * I);

    reset_peak_memory();
    min_health_memo(g);
    REQUIRE_EQ(peak_memory_bytes(), m * n * I);

    // the rolling array is smaller by a factor of about M
    REQUIRE((m + 1) * (n + 1) * I > 100 * (n + 1) * I);
}

TEST_CASE("memoization evaluates each state once: states = M*N-1, calls <= 2*M*N", "[memo]") {
    Grid g = make_grid(120, 80, 0.4, 11);
    MemoStats st;
    min_health_memo(g, &st);
    REQUIRE_EQ(st.states, 120 * 80 - 1);
    REQUIRE(st.calls <= 2LL * 120 * 80);
    REQUIRE(st.calls >= st.states);
}

TEST_CASE("forward heuristics are never better than the optimum", "[heuristic]") {
    for (int seed = 1; seed <= 300; seed++) {
        Grid g = make_grid(2 + seed % 9, 2 + (seed / 2) % 9, 0.2 + 0.15 * (seed % 5), (uint64_t)seed);
        int opt = min_health_table(g);
        REQUIRE(forward_maxsum_health(g) >= opt);
        REQUIRE(forward_greedy_health(g) >= opt);
    }
}

TEST_CASE("forward max-sum FAILS on a concrete grid (11 HP vs optimal 3)", "[heuristic][order]") {
    Grid g = grid_from_rows({{0, -10, 20}, {-1, -1, 0}});
    REQUIRE_EQ(min_health_table(g), 3);
    REQUIRE_EQ(forward_maxsum_health(g), 11);
}

TEST_CASE("forward greedy FAILS on a concrete grid (16 HP vs optimal 1)", "[heuristic][order]") {
    // Greedy grabs the +5 (bigger than +1), then every way on from there crosses a -20.
    // The route down the left side only has +1 cells and needs just 1 HP.
    Grid g = grid_from_rows({{0, 5, -30}, {1, -20, -20}, {1, 1, 0}});
    REQUIRE_EQ(min_health_table(g), 1);
    REQUIRE_EQ(forward_greedy_health(g), 16);
}

TEST_CASE("heuristics fail on a real fraction of random dungeons (so backward DP is needed)", "[heuristic]") {
    int ms_wrong = 0, gr_wrong = 0;
    const int trials = 400;
    for (int t = 0; t < trials; t++) {
        Grid g = make_grid(10, 10, 0.5, 1000 + t);
        int opt = min_health_rolling(g);
        ms_wrong += forward_maxsum_health(g) != opt;
        gr_wrong += forward_greedy_health(g) != opt;
    }
    REQUIRE(ms_wrong > 0);
    REQUIRE(gr_wrong > ms_wrong);  // the myopic greedy rule is worse than forward max-sum
    std::printf("         (10x10, density 0.5: max-sum wrong %d/%d, greedy wrong %d/%d)\n", ms_wrong, trials, gr_wrong, trials);
}

MINI_TEST_MAIN()

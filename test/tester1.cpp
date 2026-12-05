// tester1: functional correctness and edge cases of the algorithm (backward DP).
#include <filesystem>
#include <fstream>

#include "../include/dungeon.h"
#include "mini_test.h"

using namespace dungeon;

// All four implementations must return `expected`.
static void require_all(const Grid& g, int expected) {
    REQUIRE_EQ(min_health_memo(g), expected);
    REQUIRE_EQ(min_health_table(g), expected);
    REQUIRE_EQ(min_health_rolling(g), expected);
    REQUIRE_EQ(min_health_table_colmajor(g), expected);
}

TEST_CASE("1x1 grid, empty cell -> minimum health is 1", "[base][edge]") {
    require_all(grid_from_rows({{0}}), 1);
}

TEST_CASE("1x1 grid, trap -5 -> need 6; potion +10 -> still need 1", "[edge]") {
    require_all(grid_from_rows({{-5}}), 6);
    require_all(grid_from_rows({{10}}), 1);
}

TEST_CASE("classic 3x3 example from the problem statement -> 7", "[base]") {
    Grid g = grid_from_rows({{-2, -3, 3}, {-5, -10, 1}, {10, 30, -5}});
    require_all(g, 7);
}

TEST_CASE("DP table matches the hand-computed values for the 3x3 example", "[base][table]") {
    Grid g = grid_from_rows({{-2, -3, 3}, {-5, -10, 1}, {10, 30, -5}});
    TrackedArray dp = build_table(g);
    const int expected[3][3] = {{7, 5, 2}, {6, 11, 5}, {1, 1, 6}};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) REQUIRE_EQ(dp[(size_t)i * 4 + j], expected[i][j]);
}

TEST_CASE("single row and single column (only one possible path)", "[edge]") {
    // prefix sums 0,-3,-1,-5,-5 -> lowest -5 -> need 6
    require_all(grid_from_rows({{0, -3, 2, -4, 0}}), 6);
    require_all(grid_from_rows({{0}, {-3}, {2}, {-4}, {0}}), 6);
}

TEST_CASE("all potions -> 1; all traps -> 1 + total damage along the path", "[edge]") {
    require_all(grid_from_rows({{0, 5, 5}, {5, 5, 5}, {5, 5, 0}}), 1);
    // 3x3 all -2: any path visits 5 cells -> total -10 -> need 11
    require_all(grid_from_rows({{-2, -2, -2}, {-2, -2, -2}, {-2, -2, -2}}), 11);
}

TEST_CASE("order matters: a big potion AFTER a trap does not help", "[edge][order]") {
    require_all(grid_from_rows({{-3, 100}}), 4);   // must survive the first cell on its own
    require_all(grid_from_rows({{0, -7}}), 8);     // trap on the exit
    require_all(grid_from_rows({{-3, 100, -50}}), 4 + 0);  // health after the potion never gets low again
}

TEST_CASE("start and exit are traps", "[edge]") {
    require_all(grid_from_rows({{-4, 0}, {0, -6}}), 11);  // -4 ... -6 : total -10
}

TEST_CASE("safer path beats the path with the larger total", "[base][order]") {
    // Top route total +10 but needs 11 HP; bottom route total -2 but needs only 3.
    Grid g = grid_from_rows({{0, -10, 20}, {-1, -1, 0}});
    require_all(g, 3);
    REQUIRE_EQ(brute_force_health(g), 3);
}

TEST_CASE("optimal path is valid, and the answer is tight (answer-1 dies)", "[path]") {
    for (int seed = 1; seed <= 60; seed++) {
        Grid g = make_grid(2 + seed % 6, 2 + (seed / 3) % 6, 0.5, (uint64_t)seed);
        TrackedArray dp = build_table(g);
        int answer = dp[0];
        Path path = optimal_path(dp, g.rows, g.cols);

        REQUIRE(path.front() == std::make_pair(0, 0));
        REQUIRE(path.back() == std::make_pair(g.rows - 1, g.cols - 1));
        REQUIRE_EQ(path.size(), (size_t)(g.rows + g.cols - 1));
        for (size_t s = 0; s + 1 < path.size(); s++) {  // only right/down moves
            int di = path[s + 1].first - path[s].first, dj = path[s + 1].second - path[s].second;
            REQUIRE((di == 1 && dj == 0) || (di == 0 && dj == 1));
        }
        REQUIRE_EQ(required_health_for_path(g, path), answer);

        int hp = answer;  // survives with `answer`
        int lowest = hp;
        for (const auto& c : path) {
            hp += g.at(c.first, c.second);
            lowest = std::min(lowest, hp);
        }
        REQUIRE_EQ(lowest, 1);  // touches exactly 1 somewhere
    }
}

TEST_CASE("grid file round trip, and malformed files are rejected", "[io]") {
    namespace fs = std::filesystem;
    fs::path file = fs::temp_directory_path() / "dungeon_test_grid.txt";
    Grid original = make_grid(4, 6, 0.4, 7), loaded;
    std::string err;
    REQUIRE(save_grid(file.string(), original));
    REQUIRE(load_grid(file.string(), loaded, err));
    REQUIRE_EQ(loaded.rows, 4);
    REQUIRE_EQ(loaded.cols, 6);
    REQUIRE(loaded.cells == original.cells);

    { std::ofstream(file) << "2 2\n1 2 3\n"; }      // too few values
    REQUIRE(!load_grid(file.string(), loaded, err));
    { std::ofstream(file) << "0 5\n"; }             // invalid header
    REQUIRE(!load_grid(file.string(), loaded, err));
    { std::ofstream(file) << "# comment\n1 2 # trailing\n-1 5\n"; }  // comments allowed
    REQUIRE(load_grid(file.string(), loaded, err));
    REQUIRE_EQ(loaded.at(0, 0), -1);
    REQUIRE(!load_grid("/no/such/file.txt", loaded, err));
    fs::remove(file);
}

TEST_CASE("random generator: deterministic, start/exit safe, values in range", "[gen]") {
    Grid a = make_grid(30, 40, 0.5, 123), b = make_grid(30, 40, 0.5, 123), c = make_grid(30, 40, 0.5, 124);
    REQUIRE(a.cells == b.cells);
    REQUIRE(a.cells != c.cells);
    REQUIRE_EQ(a.at(0, 0), 0);
    REQUIRE_EQ(a.at(29, 39), 0);
    int traps = 0;
    for (int v : a.cells) {
        REQUIRE(v >= -25 && v <= 15);
        traps += v < 0;
    }
    REQUIRE(traps > 300 && traps < 900);  // ~50% of 1200 cells
}

MINI_TEST_MAIN()

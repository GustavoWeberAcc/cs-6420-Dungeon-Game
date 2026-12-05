// prog1: the main program. Solves a dungeon with backward DP and prints the results.
//
//   ./prog1                        solve resources/sample_dungeon.txt (the classic 3x3 example)
//   ./prog1 FILE                   solve a dungeon file (looked up in resources/ if not found)
//   ./prog1 --random M N DENS [S]  solve a random M x N dungeon (trap density DENS, seed S)
//   ./prog1 --play [--no-anim]     interactive campaign (guess the HP, watch the oracle)
//   ./prog1 --free [--no-anim]     interactive free play
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "dungeon.h"

using namespace dungeon;

static void usage() {
    std::puts("usage: prog1 [FILE | --random M N DENSITY [SEED] | --play | --free] [--no-anim]");
}

static void report(const Grid& g, const std::string& title) {
    const int m = g.rows, n = g.cols;
    std::printf("=== DUNGEON DP: minimum initial health ===\n");
    std::printf("Input: %s (%d x %d)\n\n", title.c_str(), m, n);

    const bool drawable = n <= 14 && m <= 25;
    if (drawable) {
        std::printf("Dungeon (-N trap, +N potion, S start, EXIT goal):\n%s\n", render_board(g).c_str());
    }

    // The algorithm: bottom-up backward DP (keeps the table so we can draw it and rebuild the path).
    double t0 = now_seconds();
    TrackedArray dp = build_table(g);
    double t_dp = now_seconds() - t0;
    const int answer = dp[0];

    if (drawable) {
        std::printf("Backward DP table (HP needed when ENTERING each room):\n%s\n",
                    render_board(g, &dp, m * n).c_str());
    }

    std::printf("Minimum initial health: %d\n\n", answer);

    Path path = optimal_path(dp, m, n);
    std::string moves;
    for (size_t s = 0; s + 1 < path.size(); s++) moves += path[s + 1].second > path[s].second ? 'R' : 'D';
    if (moves.size() <= 60) std::printf("Optimal path (R = right, D = down): %s\n", moves.c_str());
    else std::printf("Optimal path: %zu moves\n", moves.size());

    if (drawable) {
        std::vector<unsigned char> trail = trail_from_path(g, path);
        std::printf("%s\n", render_board(g, nullptr, -1, -1, -1, &trail).c_str());
    }

    if (path.size() <= 40) {
        std::printf("Health trace along the path (starting with %d):\n", answer);
        long long hp = answer;
        std::printf("  start: %lld\n", hp);
        for (const auto& c : path) {
            hp += g.at(c.first, c.second);
            std::printf("  (%d,%d) %+d  ->  %lld\n", c.first, c.second, g.at(c.first, c.second), hp);
        }
        std::printf("\n");
    }

    // Cross-check every variant.
    int a = min_health_memo(g), b = min_health_table(g), c = min_health_rolling(g), d = min_health_table_colmajor(g);
    bool agree = a == answer && b == answer && c == answer && d == answer;
    std::printf("Cross-check  memo=%d  table=%d  rolling=%d  column-major=%d  -> %s\n", a, b, c, d,
                agree ? "all variants agree" : "MISMATCH");
    if (m <= 8 && n <= 8) {
        int bf = brute_force_health(g);
        std::printf("Brute force over all %s paths: %d -> %s\n", "possible", bf, bf == answer ? "matches" : "MISMATCH");
    }

    // The forward baselines from the research question.
    int ms = forward_maxsum_health(g), gr = forward_greedy_health(g);
    std::printf("\nForward baselines (research question):\n");
    std::printf("  max-sum forward DP needs %d HP  (%s)\n", ms, ms == answer ? "optimal here" : "WRONG: overestimates");
    std::printf("  greedy neighbour   needs %d HP  (%s)\n", gr, gr == answer ? "optimal here" : "WRONG: overestimates");
    std::printf("  backward DP        needs %d HP  (always optimal)\n", answer);
    std::printf("\nBackward DP table built in %.3f ms\n", t_dp * 1e3);
}

int main(int argc, char** argv) {
    bool animate = true;
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--no-anim") == 0) animate = false;
        else args.push_back(argv[i]);
    }

    if (!args.empty() && args[0] == "--play") { play_campaign(animate); return 0; }
    if (!args.empty() && args[0] == "--free") { play_free_play(animate); return 0; }
    if (!args.empty() && (args[0] == "-h" || args[0] == "--help")) { usage(); return 0; }

    Grid g;
    std::string title;
    if (!args.empty() && args[0] == "--random") {
        if (args.size() < 4) { usage(); return 1; }
        int m = std::atoi(args[1].c_str()), n = std::atoi(args[2].c_str());
        double dens = std::atof(args[3].c_str());
        uint64_t seed = args.size() > 4 ? std::strtoull(args[4].c_str(), nullptr, 10) : 1;
        if (m < 1 || n < 1 || dens < 0 || dens > 1) { usage(); return 1; }
        g = make_grid(m, n, dens, seed);
        title = "random grid, trap density " + std::to_string(dens).substr(0, 4) + ", seed " + std::to_string(seed);
    } else {
        std::string path = args.empty() ? resources_dir() + "sample_dungeon.txt" : args[0];
        std::string err;
        if (!load_grid(path, g, err) && !(args.size() && load_grid(resources_dir() + args[0], g, err))) {
            std::fprintf(stderr, "error: %s\n", err.c_str());
            return 1;
        }
        title = path;
    }
    report(g, title);
    return 0;
}

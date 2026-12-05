// Interactive mode: guess the starting HP, watch the backward DP fill the table, watch the hero walk.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

#include "dungeon.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace dungeon {
namespace {

struct Level {
    const char* name;
    int rows, cols;
    double density;
    uint64_t seed;
};
const Level LEVELS[] = {
    {"Goblin Cellar", 4, 4, 0.35, 11},   {"Mushroom Tunnels", 5, 6, 0.40, 22},
    {"Crypt of Echoes", 7, 7, 0.45, 33}, {"Dragon's Vault", 9, 9, 0.50, 44},
    {"The Abyss", 11, 12, 0.50, 55},
};
const int NUM_LEVELS = (int)(sizeof LEVELS / sizeof LEVELS[0]);

struct Ctx {
    int idx, total;
    std::string name;
    int m, n;
};

void init_terminal() {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) SetConsoleMode(h, mode | 0x0004);  // ANSI clear-screen support
#endif
}

void sleep_ms(int ms) {
    if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

std::string header(const Ctx& c) {
    char buf[200];
    if (c.idx) std::snprintf(buf, sizeof buf, "=== LEVEL %d/%d: %s (%d x %d) ===\n\n", c.idx, c.total, c.name.c_str(), c.m, c.n);
    else std::snprintf(buf, sizeof buf, "=== %s (%d x %d) ===\n\n", c.name.c_str(), c.m, c.n);
    return buf;
}

void show(const std::string& frame) {
    std::fputs("\033[H\033[2J", stdout);  // clear screen
    std::fputs(frame.c_str(), stdout);
    std::fflush(stdout);
}

bool read_line(std::string& s) { return (bool)std::getline(std::cin, s); }

void wait_enter(const char* msg = "Press Enter to continue...") {
    std::string tmp;
    std::printf("%s", msg);
    std::fflush(stdout);
    read_line(tmp);
}

int ask_guess() {
    std::string line;
    for (;;) {
        std::printf("How much HP should the hero start with? (Enter = ask the Oracle): ");
        std::fflush(stdout);
        if (!read_line(line) || line.empty()) return -1;
        char* end = nullptr;
        long v = std::strtol(line.c_str(), &end, 10);
        if (*end == '\0' && v >= 1 && v < 1000000) return (int)v;
        std::printf("Enter a whole number >= 1 (or press Enter to ask the Oracle).\n");
    }
}

void oracle(const Grid& g, const TrackedArray& dp, const Ctx& c, bool animate) {
    const int m = g.rows, n = g.cols, total = m * n;
    int delay = std::min(60, std::max(4, 1200 / total));
    for (int k = 0; k <= total; k++) {
        if (!animate && k < total) continue;
        int ci = -1, cj = -1;
        if (k < total) {
            ci = m - 1 - k / n;
            cj = n - 1 - k % n;
        }
        std::string f = header(c) + render_board(g, &dp, k, ci, cj);
        char buf[200];
        if (k < total) {
            std::snprintf(buf, sizeof buf,
                          "\nThe Oracle fills the table BACKWARDS (exit -> start)\nneed(%d,%d) = max(1, min(below, right) - cell) = %d\n",
                          ci, cj, dp[(size_t)ci * (n + 1) + cj]);
            f += buf;
        } else {
            f += "\nTable complete. Each room shows the HP needed when ENTERING it.\n";
        }
        show(f);
        if (animate) sleep_ms(delay);
    }
}

bool walk(const Grid& g, const Path& path, int start_hp, const Ctx& c, bool animate) {
    std::vector<unsigned char> trail((size_t)g.rows * g.cols, 0);
    int hp = start_hp;
    for (size_t s = 0; s < path.size(); s++) {
        int i = path[s].first, j = path[s].second;
        hp += g.at(i, j);
        if (s + 1 < path.size()) trail[(size_t)i * g.cols + j] = path[s + 1].second > j ? 1 : 2;
        char buf[200];
        if (hp <= 0) {
            std::snprintf(buf, sizeof buf, "The hero dies at room (%d,%d)!   X = where you fell\n", i, j);
            show(header(c) + render_board(g, nullptr, -1, -1, -1, &trail, -1, -1, i, j) + "\n" +
                 render_health_bar(0, start_hp) + buf);
            return false;
        }
        int d = g.at(i, j);
        std::string what = d < 0 ? "trap " + std::to_string(d) : d > 0 ? "potion +" + std::to_string(d) : "empty room";
        std::snprintf(buf, sizeof buf, "Step %zu/%zu at (%d,%d): ", s, path.size() - 1, i, j);
        show(header(c) + render_board(g, nullptr, -1, -1, -1, &trail, i, j) + "\n" + render_health_bar(hp, start_hp) +
             buf + what + "\n");
        if (animate) sleep_ms(180);
    }
    return true;
}

std::string stars_text(int stars) {
    std::string s = "[";
    for (int k = 0; k < 3; k++) s += k < stars ? '*' : '-';
    return s + "]";
}

int play_level(const Grid& g, const Ctx& c, bool animate) {
    TrackedArray dp = build_table(g);
    int answer = dp[0];

    show(header(c) + render_board(g) +
         "\n-N trap   +N potion   S start   EXIT goal   > v path   @ hero\n"
         "Move right or down only. HP must stay at 1 or more.\n\n");
    int guess = ask_guess();

    oracle(g, dp, c, animate);
    std::printf("\nMinimum starting HP = %d. ", answer);
    wait_enter("Press Enter to send the hero in...");

    Path path = optimal_path(dp, g.rows, g.cols);
    int start_hp = guess > 0 ? guess : answer;
    bool survived = walk(g, path, start_hp, c, animate);

    int stars = 0;
    std::printf("\n");
    if (guess < 0) std::printf("Oracle-guided run. Answer: %d HP.", answer);
    else if (!survived) std::printf("Not enough HP. You guessed %d, you needed %d.", guess, answer);
    else if (guess == answer) { stars = 3; std::printf("PERFECT! Exactly %d HP.", answer); }
    else if (guess - answer <= 5) { stars = 2; std::printf("Survived (needed %d, you gave %d: slightly too safe).", answer, guess); }
    else { stars = 1; std::printf("Survived, but wasteful (needed %d, you gave %d).", answer, guess); }
    std::printf("  %s\n", stars_text(stars).c_str());
    wait_enter();
    return stars;
}

double ask_number(const char* label, double def, double lo, double hi) {
    std::string line;
    for (;;) {
        std::printf("%s [%g]: ", label, def);
        std::fflush(stdout);
        if (!read_line(line) || line.empty()) return def;
        char* end = nullptr;
        double v = std::strtod(line.c_str(), &end);
        if (*end == '\0' && v >= lo && v <= hi) return v;
        std::printf("Enter a value between %g and %g.\n", lo, hi);
    }
}

}  // namespace

void play_campaign(bool animate) {
    init_terminal();
    int total = 0, stars[16] = {0};
    for (int k = 0; k < NUM_LEVELS; k++) {
        const Level& L = LEVELS[k];
        Grid g = make_grid(L.rows, L.cols, L.density, L.seed);
        stars[k] = play_level(g, Ctx{k + 1, NUM_LEVELS, L.name, L.rows, L.cols}, animate);
        total += stars[k];
    }
    std::printf("\n=== CAMPAIGN COMPLETE ===\n\n");
    for (int k = 0; k < NUM_LEVELS; k++) std::printf("  %-20s %s\n", LEVELS[k].name, stars_text(stars[k]).c_str());
    std::printf("\n  Total: %d/%d stars\n\n", total, 3 * NUM_LEVELS);
}

void play_free_play(bool animate) {
    init_terminal();
    std::printf("\n=== FREE PLAY: design your own dungeon ===\n\n");
    int m = (int)ask_number("Rows (2-12)", 6, 2, 12);
    int n = (int)ask_number("Columns (2-14)", 8, 2, 14);
    double dens = ask_number("Trap density 0.0-1.0", 0.45, 0.0, 1.0);
    uint64_t seed = (uint64_t)ask_number("Seed (any integer)", 1, 0, 1e9);
    play_level(make_grid(m, n, dens, seed), Ctx{0, 0, "Custom Dungeon", m, n}, animate);
}

}  // namespace dungeon

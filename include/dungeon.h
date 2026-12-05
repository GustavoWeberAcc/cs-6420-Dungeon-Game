// Dungeon Game: backward dynamic programming (CS 6420, Module E).
//
// need[i][j] = minimum health required on ENTERING cell (i,j):
//     need[i][j] = max(1, min(need[i+1][j], need[i][j+1]) - grid[i][j])
//     need[exit] = max(1, 1 - grid[exit])
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dungeon {

constexpr int INF = 1 << 29;

// ------------------------------------------------------------------ grid
struct Grid {
    int rows = 0, cols = 0;
    std::vector<int> cells;  // row-major

    int& at(int i, int j) { return cells[(size_t)i * cols + j]; }
    int at(int i, int j) const { return cells[(size_t)i * cols + j]; }
};

// Random dungeon: start and exit are 0; each other cell is a trap (-3..-25) with
// probability trap_density, otherwise a potion/empty (0..15). Same output on every platform.
Grid make_grid(int rows, int cols, double trap_density, uint64_t seed);
Grid grid_from_rows(const std::vector<std::vector<int>>& rows);

// Text format: first line "rows cols", then `rows` lines of `cols` integers. '#' starts a comment.
bool load_grid(const std::string& path, Grid& out, std::string& error);
bool save_grid(const std::string& path, const Grid& g);

// ------------------------------------------------------------------ tracked memory
// Integer array whose size is counted, so we can report the peak auxiliary memory of each algorithm.
class TrackedArray {
public:
    TrackedArray() = default;
    TrackedArray(size_t n, int fill);
    TrackedArray(TrackedArray&& o) noexcept;
    TrackedArray& operator=(TrackedArray&& o) noexcept;
    TrackedArray(const TrackedArray&) = delete;
    TrackedArray& operator=(const TrackedArray&) = delete;
    ~TrackedArray();
    int& operator[](size_t i) { return p_[i]; }
    int operator[](size_t i) const { return p_[i]; }
    size_t size() const { return n_; }

private:
    int* p_ = nullptr;
    size_t n_ = 0;
};
void reset_peak_memory();
size_t peak_memory_bytes();

// ------------------------------------------------------------------ the algorithm (3 variants + 1 locality probe)
struct MemoStats {
    long long calls = 0;   // recursive calls made
    long long states = 0;  // distinct states actually computed
};
int min_health_memo(const Grid& g, MemoStats* stats = nullptr);  // top-down, O(MN) space
int min_health_table(const Grid& g);                              // bottom-up 2D, O(MN) space
int min_health_rolling(const Grid& g);                            // bottom-up 1D, O(N) space
int min_health_table_colmajor(const Grid& g);                     // same 2D table, cache-unfriendly order

// Full DP table, (rows+1) x (cols+1), INF sentinel border. Index: i*(cols+1)+j.
TrackedArray build_table(const Grid& g);
using Path = std::vector<std::pair<int, int>>;
Path optimal_path(const TrackedArray& dp, int rows, int cols);
// Minimum starting health needed to survive one specific path.
int required_health_for_path(const Grid& g, const Path& path);

// ------------------------------------------------------------------ forward baselines (research question)
int forward_maxsum_health(const Grid& g);  // forward DP: path with the largest total, then size the health
int forward_greedy_health(const Grid& g);  // step to the better neighbour at each cell

// Exhaustive search over all paths. Exponential: only for grids up to about 8 x 8.
int brute_force_health(const Grid& g);

// ------------------------------------------------------------------ ASCII drawing (alg_render.cpp)
// Rooms drawn with '_' and '|':
//      _______ _______
//     |   S   |  -20  |
//     |_______|_______|
// dp != nullptr : draw the DP table (cells whose fill order < reveal are shown, others '.')
// ci,cj         : cell being computed, drawn as [n]
// trail         : rows*cols array, 1 = path went right, 2 = path went down
// hi,hj / di,dj : hero '@' / death 'X'
std::string render_board(const Grid& g, const TrackedArray* dp = nullptr, int reveal = -1, int ci = -1,
                         int cj = -1, const std::vector<unsigned char>* trail = nullptr, int hi = -1,
                         int hj = -1, int di = -1, int dj = -1);
std::string render_health_bar(int hp, int max_hp);
std::vector<unsigned char> trail_from_path(const Grid& g, const Path& path);

// ------------------------------------------------------------------ interactive game (alg_game.cpp)
void play_campaign(bool animate);
void play_free_play(bool animate);

// ------------------------------------------------------------------ helpers
double now_seconds();
std::string resources_dir();  // "../resources/" when run from build/, else "resources/"

}  // namespace dungeon

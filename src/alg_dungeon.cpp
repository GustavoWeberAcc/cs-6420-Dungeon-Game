// The algorithm: bottom-up backward dynamic programming for the Dungeon Game,
// plus the top-down and space-optimised variants and the forward baselines.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <sstream>

#include "dungeon.h"

namespace dungeon {

// =========================================================== tracked memory
static size_t g_cur = 0, g_peak = 0;

TrackedArray::TrackedArray(size_t n, int fill) : n_(n) {
    p_ = static_cast<int*>(std::malloc(n * sizeof(int)));
    if (!p_) throw std::bad_alloc();
    std::fill(p_, p_ + n, fill);
    g_cur += n * sizeof(int);
    if (g_cur > g_peak) g_peak = g_cur;
}
TrackedArray::TrackedArray(TrackedArray&& o) noexcept : p_(o.p_), n_(o.n_) {
    o.p_ = nullptr;
    o.n_ = 0;
}
TrackedArray& TrackedArray::operator=(TrackedArray&& o) noexcept {
    if (this != &o) {
        if (p_) {
            std::free(p_);
            g_cur -= n_ * sizeof(int);
        }
        p_ = o.p_;
        n_ = o.n_;
        o.p_ = nullptr;
        o.n_ = 0;
    }
    return *this;
}
TrackedArray::~TrackedArray() {
    if (p_) {
        std::free(p_);
        g_cur -= n_ * sizeof(int);
    }
}
void reset_peak_memory() { g_peak = g_cur; }
size_t peak_memory_bytes() { return g_peak; }

// =========================================================== grid generation / io
static uint64_t rng_state;
static uint32_t rng_next() {  // xorshift64*: identical dungeons on every platform
    rng_state ^= rng_state >> 12;
    rng_state ^= rng_state << 25;
    rng_state ^= rng_state >> 27;
    return (uint32_t)((rng_state * 2685821657736338717ULL) >> 32);
}
static double rng_unit() { return rng_next() / 4294967296.0; }
static int rng_range(int lo, int hi) { return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1)); }

Grid make_grid(int rows, int cols, double trap_density, uint64_t seed) {
    Grid g;
    g.rows = rows;
    g.cols = cols;
    g.cells.assign((size_t)rows * cols, 0);
    rng_state = seed * 0x9E3779B97F4A7C15ULL + 0x1234567ULL;
    if (rng_state == 0) rng_state = 88172645463325252ULL;
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            int v;
            if ((i == 0 && j == 0) || (i == rows - 1 && j == cols - 1)) v = 0;
            else if (rng_unit() < trap_density) v = -rng_range(3, 25);
            else v = rng_range(0, 15);
            g.at(i, j) = v;
        }
    }
    return g;
}

Grid grid_from_rows(const std::vector<std::vector<int>>& rows) {
    Grid g;
    g.rows = (int)rows.size();
    g.cols = rows.empty() ? 0 : (int)rows[0].size();
    for (const auto& r : rows) g.cells.insert(g.cells.end(), r.begin(), r.end());
    return g;
}

bool load_grid(const std::string& path, Grid& out, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open file: " + path;
        return false;
    }
    std::string text, line;
    while (std::getline(in, line)) {
        size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        text += line + "\n";
    }
    std::istringstream ss(text);
    int m, n;
    if (!(ss >> m >> n) || m < 1 || n < 1) {
        error = "first line must be: rows cols (both >= 1)";
        return false;
    }
    Grid g;
    g.rows = m;
    g.cols = n;
    g.cells.resize((size_t)m * n);
    for (size_t k = 0; k < g.cells.size(); k++) {
        if (!(ss >> g.cells[k])) {
            error = "expected " + std::to_string(g.cells.size()) + " cell values, found " + std::to_string(k);
            return false;
        }
    }
    out = std::move(g);
    return true;
}

bool save_grid(const std::string& path, const Grid& g) {
    std::ofstream out(path);
    if (!out) return false;
    out << g.rows << " " << g.cols << "\n";
    for (int i = 0; i < g.rows; i++) {
        for (int j = 0; j < g.cols; j++) out << g.at(i, j) << (j + 1 < g.cols ? " " : "\n");
    }
    return (bool)out;
}

// =========================================================== variant 1: top-down memoization
namespace {
struct Memo {
    const Grid& g;
    TrackedArray memo;  // 0 = not computed yet (valid answers are >= 1)
    MemoStats* stats;

    int solve(int i, int j) {
        if (stats) stats->calls++;
        const int m = g.rows, n = g.cols;
        if (i == m - 1 && j == n - 1) return std::max(1, 1 - g.at(i, j));
        size_t idx = (size_t)i * n + j;
        if (memo[idx]) return memo[idx];
        if (stats) stats->states++;
        int best = INF;
        if (i + 1 < m) best = solve(i + 1, j);
        if (j + 1 < n) best = std::min(best, solve(i, j + 1));
        return memo[idx] = std::max(1, best - g.at(i, j));
    }
};
}  // namespace

int min_health_memo(const Grid& g, MemoStats* stats) {
    Memo memo{g, TrackedArray((size_t)g.rows * g.cols, 0), stats};
    if (stats) *stats = MemoStats{};
    return memo.solve(0, 0);
}

// =========================================================== variant 2: bottom-up 2D table
TrackedArray build_table(const Grid& g) {
    const int m = g.rows, n = g.cols;
    const size_t W = (size_t)n + 1;
    TrackedArray dp((size_t)(m + 1) * W, INF);
    dp[(size_t)m * W + (n - 1)] = 1;  // virtual cells just past the exit
    dp[(size_t)(m - 1) * W + n] = 1;
    for (int i = m - 1; i >= 0; i--) {
        for (int j = n - 1; j >= 0; j--) {
            int best = std::min(dp[(size_t)(i + 1) * W + j], dp[(size_t)i * W + j + 1]);
            dp[(size_t)i * W + j] = std::max(1, best - g.at(i, j));
        }
    }
    return dp;
}

int min_health_table(const Grid& g) { return build_table(g)[0]; }

// Same table, but visiting columns in the outer loop: every step jumps a whole row in memory.
int min_health_table_colmajor(const Grid& g) {
    const int m = g.rows, n = g.cols;
    const size_t W = (size_t)n + 1;
    TrackedArray dp((size_t)(m + 1) * W, INF);
    dp[(size_t)m * W + (n - 1)] = 1;
    dp[(size_t)(m - 1) * W + n] = 1;
    for (int j = n - 1; j >= 0; j--) {
        for (int i = m - 1; i >= 0; i--) {
            int best = std::min(dp[(size_t)(i + 1) * W + j], dp[(size_t)i * W + j + 1]);
            dp[(size_t)i * W + j] = std::max(1, best - g.at(i, j));
        }
    }
    return dp[0];
}

// =========================================================== variant 3: rolling 1D array
int min_health_rolling(const Grid& g) {
    const int m = g.rows, n = g.cols;
    TrackedArray dp((size_t)n + 1, INF);
    dp[n - 1] = 1;
    for (int i = m - 1; i >= 0; i--) {
        for (int j = n - 1; j >= 0; j--) {
            int best = std::min(dp[j], dp[j + 1]);  // dp[j] still holds the row below
            dp[j] = std::max(1, best - g.at(i, j));
        }
    }
    return dp[0];
}

// =========================================================== path helpers
Path optimal_path(const TrackedArray& dp, int m, int n) {
    const size_t W = (size_t)n + 1;
    Path path{{0, 0}};
    int i = 0, j = 0;
    while (!(i == m - 1 && j == n - 1)) {
        if (dp[(size_t)(i + 1) * W + j] <= dp[(size_t)i * W + j + 1]) i++;
        else j++;
        path.push_back({i, j});
    }
    return path;
}

int required_health_for_path(const Grid& g, const Path& path) {
    long long h = 0, low = 0;
    for (const auto& c : path) {
        h += g.at(c.first, c.second);
        low = std::min(low, h);
    }
    return (int)(1 - low);  // low <= 0, so this is always >= 1
}

// =========================================================== forward baselines
int forward_maxsum_health(const Grid& g) {
    const int m = g.rows, n = g.cols;
    const int NEG = -INF;
    TrackedArray best((size_t)m * n, 0);
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < n; j++) {
            int prev;
            if (i == 0 && j == 0) prev = 0;
            else prev = std::max(i > 0 ? best[(size_t)(i - 1) * n + j] : NEG, j > 0 ? best[(size_t)i * n + j - 1] : NEG);
            best[(size_t)i * n + j] = prev + g.at(i, j);
        }
    }
    Path rev{{m - 1, n - 1}};
    int i = m - 1, j = n - 1;
    while (i > 0 || j > 0) {
        if (i == 0) j--;
        else if (j == 0) i--;
        else if (best[(size_t)(i - 1) * n + j] >= best[(size_t)i * n + j - 1]) i--;
        else j--;
        rev.push_back({i, j});
    }
    std::reverse(rev.begin(), rev.end());
    return required_health_for_path(g, rev);
}

int forward_greedy_health(const Grid& g) {
    const int m = g.rows, n = g.cols;
    Path path{{0, 0}};
    int i = 0, j = 0;
    while (!(i == m - 1 && j == n - 1)) {
        if (i == m - 1) j++;
        else if (j == n - 1) i++;
        else if (g.at(i + 1, j) >= g.at(i, j + 1)) i++;
        else j++;
        path.push_back({i, j});
    }
    return required_health_for_path(g, path);
}

// =========================================================== brute force (test oracle)
namespace {
void brute(const Grid& g, int i, int j, long long h, long long low, long long& best) {
    h += g.at(i, j);
    low = std::min(low, h);
    if (i == g.rows - 1 && j == g.cols - 1) {
        best = std::min(best, 1 - low);
        return;
    }
    if (i + 1 < g.rows) brute(g, i + 1, j, h, low, best);
    if (j + 1 < g.cols) brute(g, i, j + 1, h, low, best);
}
}  // namespace

int brute_force_health(const Grid& g) {
    long long best = INF;
    brute(g, 0, 0, 0, 0, best);
    return (int)best;
}

// =========================================================== helpers
double now_seconds() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

std::string resources_dir() {
    namespace fs = std::filesystem;
    if (fs::is_directory("../resources")) return "../resources/";
    if (fs::is_directory("resources")) return "resources/";
    return "";
}

}  // namespace dungeon

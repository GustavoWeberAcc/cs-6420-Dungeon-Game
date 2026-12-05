// Plain-ASCII drawing of dungeons, DP tables and paths (rooms made of '_' and '|').
#include <cstdio>
#include <cstring>

#include "dungeon.h"

namespace dungeon {

static const int CELL_W = 7;

static std::string cell_text(const Grid& g, const TrackedArray* dp, int reveal, int ci, int cj,
                             const std::vector<unsigned char>* trail, int hi, int hj, int di, int dj,
                             int i, int j) {
    const int m = g.rows, n = g.cols;
    char txt[32];
    int v = g.at(i, j);

    if (dp) {
        size_t order = (size_t)(m - 1 - i) * n + (n - 1 - j);
        if (reveal >= 0 && order < (size_t)reveal) {
            int need = (*dp)[(size_t)i * (n + 1) + j];
            if (ci == i && cj == j) std::snprintf(txt, sizeof txt, "[%d]", need);
            else std::snprintf(txt, sizeof txt, "%d", need);
        } else {
            std::snprintf(txt, sizeof txt, ".");
        }
        return txt;
    }
    if (di == i && dj == j) return "X";
    if (hi == i && hj == j) return "@";

    if (i == 0 && j == 0) std::snprintf(txt, sizeof txt, "S");
    else if (i == m - 1 && j == n - 1) std::snprintf(txt, sizeof txt, "EXIT");
    else if (v < 0) std::snprintf(txt, sizeof txt, "%d", v);
    else if (v > 0) std::snprintf(txt, sizeof txt, "+%d", v);
    else std::snprintf(txt, sizeof txt, "0");

    std::string s = txt;
    if (trail) {
        unsigned char d = (*trail)[(size_t)i * n + j];
        if (d == 1) s += ">";
        if (d == 2) s += "v";
    }
    return s;
}

std::string render_board(const Grid& g, const TrackedArray* dp, int reveal, int ci, int cj,
                         const std::vector<unsigned char>* trail, int hi, int hj, int di, int dj) {
    std::string out;
    for (int j = 0; j < g.cols; j++) out += " " + std::string(CELL_W, '_');  // roof
    out += "\n";
    for (int i = 0; i < g.rows; i++) {
        for (int j = 0; j < g.cols; j++) {  // contents
            std::string t = cell_text(g, dp, reveal, ci, cj, trail, hi, hj, di, dj, i, j);
            if ((int)t.size() > CELL_W) t.resize(CELL_W);
            int left = (CELL_W - (int)t.size()) / 2, right = CELL_W - (int)t.size() - left;
            out += "|" + std::string(left, ' ') + t + std::string(right, ' ');
        }
        out += "|\n";
        for (int j = 0; j < g.cols; j++) out += "|" + std::string(CELL_W, '_');  // floor
        out += "|\n";
    }
    return out;
}

std::string render_health_bar(int hp, int max_hp) {
    const int width = 30;
    if (max_hp < 1) max_hp = 1;
    int filled = (int)((double)width * hp / max_hp + 0.5);
    filled = filled < 0 ? 0 : (filled > width ? width : filled);
    char tail[64];
    std::snprintf(tail, sizeof tail, "] %d/%d\n", hp, max_hp);
    return "HP [" + std::string(filled, '#') + std::string(width - filled, '.') + tail;
}

std::vector<unsigned char> trail_from_path(const Grid& g, const Path& path) {
    std::vector<unsigned char> trail((size_t)g.rows * g.cols, 0);
    for (size_t s = 0; s + 1 < path.size(); s++) {
        trail[(size_t)path[s].first * g.cols + path[s].second] = path[s + 1].second > path[s].second ? 1 : 2;
    }
    return trail;
}

}  // namespace dungeon

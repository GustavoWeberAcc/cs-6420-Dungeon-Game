// prog2: experiments that answer the research question.
//   E1  runtime + peak memory: memo vs 2D table vs 1D rolling (+ column-major locality probe)
//   E2  forward heuristics vs backward DP: how often and by how much do they get it wrong?
//
//   ./prog2 [quick|standard|full]     writes results_scaling.csv and results_heuristics.csv to resources/
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "dungeon.h"

using namespace dungeon;

namespace {

struct Variant {
    const char* name;
    std::function<int(const Grid&)> fn;
};

const std::vector<Variant>& variants() {
    static const std::vector<Variant> v = {
        {"memo (top-down)", [](const Grid& g) { return min_health_memo(g); }},
        {"table (2D)", [](const Grid& g) { return min_health_table(g); }},
        {"rolling (1D)", [](const Grid& g) { return min_health_rolling(g); }},
        {"table col-major", [](const Grid& g) { return min_health_table_colmajor(g); }},
    };
    return v;
}

std::string fmt_time(double s) {
    char b[32];
    if (s < 1e-3) std::snprintf(b, sizeof b, "%8.2f us", s * 1e6);
    else if (s < 1.0) std::snprintf(b, sizeof b, "%8.2f ms", s * 1e3);
    else std::snprintf(b, sizeof b, "%8.3f s ", s);
    return b;
}

std::vector<int> sizes_for(const std::string& preset) {
    if (preset == "quick") return {10, 50, 100, 250, 500};
    if (preset == "full") return {10, 50, 100, 250, 500, 1000, 2000, 3000, 5000};
    return {10, 50, 100, 250, 500, 1000};
}

void experiment_scaling(const std::string& preset, const std::string& out_dir) {
    const std::pair<const char*, double> densities[] = {{"sparse", 0.20}, {"dense", 0.80}};
    FILE* csv = std::fopen((out_dir + "results_scaling.csv").c_str(), "w");
    if (csv) std::fprintf(csv, "density_name,trap_density,size,variant,time_s,peak_mem_bytes,answer,memo_calls,memo_states\n");

    std::printf("=== E1: runtime and peak auxiliary memory (best of N runs) ===\n");
    for (const auto& d : densities) {
        std::printf("\n--- %s traps (density %.2f) ---\n", d.first, d.second);
        std::printf("%11s %-17s%12s %12s  %9s  speed\n", "grid", "variant", "time", "peak mem", "answer");
        for (int size : sizes_for(preset)) {
            Grid g = make_grid(size, size, d.second, (uint64_t)size);
            size_t cells = (size_t)size * size;
            int reps = std::min(1000, (int)(200000 / cells) + 3);

            std::vector<double> best(variants().size(), 1e30);
            std::vector<int> ans(variants().size(), 0);
            for (size_t v = 0; v < variants().size(); v++) {
                for (int r = 0; r < reps; r++) {
                    double t0 = now_seconds();
                    ans[v] = variants()[v].fn(g);
                    best[v] = std::min(best[v], now_seconds() - t0);
                }
            }
            MemoStats ms;
            min_health_memo(g, &ms);
            double slowest = *std::max_element(best.begin(), best.end());

            for (size_t v = 0; v < variants().size(); v++) {
                reset_peak_memory();
                variants()[v].fn(g);
                size_t peak = peak_memory_bytes();
                char label[32];
                std::snprintf(label, sizeof label, "%dx%d", size, size);
                std::printf("%11s %-17s%12s %9.3f MB  %9d  ", label, variants()[v].name, fmt_time(best[v]).c_str(),
                            peak / 1048576.0, ans[v]);
                int bar = std::max(1, (int)(24.0 * best[v] / slowest + 0.5));
                std::printf("%s\n", std::string(bar, '#').c_str());
                if (csv)
                    std::fprintf(csv, "%s,%.2f,%d,%s,%.9f,%zu,%d,%lld,%lld\n", d.first, d.second, size, variants()[v].name,
                                 best[v], peak, ans[v], v == 0 ? ms.calls : 0LL, v == 0 ? ms.states : 0LL);
            }
            bool agree = ans[0] == ans[1] && ans[1] == ans[2] && ans[2] == ans[3];
            std::printf("%11s %s   (memo: %lld calls for %lld states)\n\n", "", agree ? "OK: all variants agree" : "ERROR: MISMATCH",
                        ms.calls, ms.states);
        }
    }
    if (csv) std::fclose(csv);
}

void experiment_heuristics(const std::string& preset, const std::string& out_dir) {
    const double densities[] = {0.20, 0.40, 0.60, 0.80};
    struct Row { int size, trials; };
    std::vector<Row> rows = {{5, 2000}, {10, 1000}, {20, 500}, {50, 200}, {100, 100}, {200, 50}};
    if (preset == "quick") rows = {{5, 500}, {10, 300}, {20, 100}, {50, 50}};

    FILE* csv = std::fopen((out_dir + "results_heuristics.csv").c_str(), "w");
    if (csv)
        std::fprintf(csv, "trap_density,size,trials,mean_optimal,maxsum_wrong_pct,maxsum_mean_ratio,maxsum_max_ratio,greedy_wrong_pct,greedy_mean_ratio,greedy_max_ratio\n");

    std::printf("=== E2: forward heuristics vs backward DP (ratio = heuristic answer / optimal answer) ===\n");
    std::printf("%8s %6s %7s %9s | %10s %9s %9s | %10s %9s %9s\n", "density", "size", "trials", "mean opt", "maxsum %wrong",
                "mean ratio", "max ratio", "greedy %wrong", "mean ratio", "max ratio");
    for (double dens : densities) {
        for (const Row& r : rows) {
            long long opt_sum = 0;
            int ms_wrong = 0, gr_wrong = 0;
            double ms_ratio = 0, gr_ratio = 0, ms_max = 1, gr_max = 1;
            for (int t = 0; t < r.trials; t++) {
                Grid g = make_grid(r.size, r.size, dens, (uint64_t)r.size * 1000003ULL + t);
                int opt = min_health_rolling(g);
                int ms = forward_maxsum_health(g), gr = forward_greedy_health(g);
                opt_sum += opt;
                ms_wrong += ms != opt;
                gr_wrong += gr != opt;
                ms_ratio += (double)ms / opt;
                gr_ratio += (double)gr / opt;
                ms_max = std::max(ms_max, (double)ms / opt);
                gr_max = std::max(gr_max, (double)gr / opt);
            }
            double T = r.trials;
            std::printf("%8.2f %6d %7d %9.1f | %13.1f %10.3f %9.2f | %13.1f %10.3f %9.2f\n", dens, r.size, r.trials,
                        opt_sum / T, 100.0 * ms_wrong / T, ms_ratio / T, ms_max, 100.0 * gr_wrong / T, gr_ratio / T, gr_max);
            if (csv)
                std::fprintf(csv, "%.2f,%d,%d,%.3f,%.2f,%.4f,%.4f,%.2f,%.4f,%.4f\n", dens, r.size, r.trials, opt_sum / T,
                             100.0 * ms_wrong / T, ms_ratio / T, ms_max, 100.0 * gr_wrong / T, gr_ratio / T, gr_max);
        }
        std::printf("\n");
    }
    if (csv) std::fclose(csv);
}

}  // namespace

int main(int argc, char** argv) {
    std::string preset = argc > 1 ? argv[1] : "standard";
    if (preset != "quick" && preset != "standard" && preset != "full") {
        std::puts("usage: prog2 [quick|standard|full]");
        return 1;
    }
    std::string out_dir = resources_dir();
#ifndef NDEBUG
    std::puts("NOTE: Debug build detected. Build with -O2 -DNDEBUG (see Makefile) for meaningful timings.\n");
#endif
    experiment_scaling(preset, out_dir);
    experiment_heuristics(preset, out_dir);
    std::printf("CSV files written to %s\n", out_dir.empty() ? "./" : out_dir.c_str());
    return 0;
}

# Dungeon Game: Backward Dynamic Programming (CS 6420, Module E)

Minimum initial health for a right/down grid walk where health must stay >= 1 at every step.

    need[i][j] = max(1, min(need[i+1][j], need[i][j+1]) - grid[i][j])
    need[exit] = max(1, 1 - grid[exit])

## Files (match the starter repo layout)
| Path | What it is |
|---|---|
| `include/dungeon.h` | public API |
| `src/alg_dungeon.cpp` | **the algorithm**: top-down memo, bottom-up 2D table, 1D rolling array, column-major probe, forward max-sum and greedy baselines, brute force oracle, grid generator and file I/O |
| `src/alg_render.cpp` | ASCII drawing of dungeons / DP tables / paths (rooms made of `_` and `|`) |
| `src/alg_game.cpp` | interactive campaign + free play |
| `src/prog1.cpp` | **main program**: solves a dungeon and prints the results |
| `src/prog2.cpp` | **experiments** for the research question, writes CSV files to `resources/` |
| `test/tester1.cpp` | 12 test cases: base cases, edge cases, path validity, file I/O, generator |
| `test/tester2.cpp` | 9 test cases: agreement with brute force, scale, space claims, memo statistics, forward-heuristic failures |
| `test/mini_test.h` | tiny dependency-free test framework (Catch2-style macros and `[tag]` filtering) |
| `resources/` | sample dungeons (`sample_dungeon.txt`, `greedy_trap.txt`) and experiment output (`results_*.csv`, `prog2_full_output.txt`) |
| `Makefile` | plain-make build (no CMake needed) |

## Build on Kali / any Linux

    sudo apt install build-essential        # g++ and make (cmake only if you use the starter's CMake)
    make                                    # builds build/prog1 prog2 tester1 tester2
    make test                               # runs both testers

With the starter's CMake instead:

    cd build && cmake .. && make tester1 tester2 prog1 prog2

## Run

    cd build
    ./prog1                          # solve resources/sample_dungeon.txt, draw everything
    ./prog1 greedy_trap.txt          # a grid where forward max-sum fails (11 HP vs optimal 3)
    ./prog1 --random 8 10 0.5 42     # random dungeon: rows cols trap-density seed
    ./prog1 --play                   # interactive campaign (--no-anim to skip animation)
    ./tester1 ; ./tester2            # tests (./tester1 [edge] runs only the [edge] cases)
    ./prog2 quick|standard|full      # experiments (full = up to 5000 x 5000, about 10 s)

Dungeon file format: first line `rows cols`, then the grid; `#` starts a comment.

## Important for timings
Build with optimisation (`-O2 -DNDEBUG`, which the Makefile does). Debug builds are far slower and
not representative. The CSV files in `resources/` were produced in a cloud sandbox (Xeon 2.3 GHz,
1 core, g++ 13.3): re-run `./prog2 full` on your own machine and cite *those* numbers.

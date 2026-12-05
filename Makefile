# Plain-make build (works on Kali / any Linux with g++ and make). The starter's CMake also works.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Iinclude
ALG      := $(wildcard src/alg_*.cpp)

all: build/prog1 build/prog2 build/tester1 build/tester2

build/prog1:   src/prog1.cpp   $(ALG) include/dungeon.h | build
	$(CXX) $(CXXFLAGS) -o $@ src/prog1.cpp $(ALG)
build/prog2:   src/prog2.cpp   $(ALG) include/dungeon.h | build
	$(CXX) $(CXXFLAGS) -o $@ src/prog2.cpp $(ALG)
build/tester1: test/tester1.cpp $(ALG) include/dungeon.h test/mini_test.h | build
	$(CXX) $(CXXFLAGS) -o $@ test/tester1.cpp $(ALG)
build/tester2: test/tester2.cpp $(ALG) include/dungeon.h test/mini_test.h | build
	$(CXX) $(CXXFLAGS) -o $@ test/tester2.cpp $(ALG)
build:
	mkdir -p build

test: build/tester1 build/tester2
	cd build && ./tester1 && ./tester2
run: build/prog1
	cd build && ./prog1
bench: build/prog2
	cd build && ./prog2 standard
clean:
	rm -f build/prog1 build/prog2 build/tester1 build/tester2

.PHONY: all test run bench clean

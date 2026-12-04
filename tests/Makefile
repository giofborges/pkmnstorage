# Host build of the portable core. HOSTCXX can be g++ or clang++.
HOSTCXX ?= g++
FLAGS   := -std=c++17 -Wall -Wextra -g -I../include
SRC     := host_tests.cpp $(wildcard ../source/core/*.cpp)

host_tests: $(SRC) $(wildcard ../include/core/*.hpp)
	$(HOSTCXX) $(FLAGS) $(SRC) -o $@

.PHONY: run clean
run: host_tests
	./host_tests

clean:
	rm -f host_tests host_tests.exe

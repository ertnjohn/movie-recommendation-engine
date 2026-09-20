CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

SOURCES = file.cpp recommendation.cpp

program: $(SOURCES) main.cpp graph.h
	$(CXX) $(CXXFLAGS) $(SOURCES) main.cpp -o $@

test_program: $(SOURCES) tests/test_main.cpp graph.h
	$(CXX) $(CXXFLAGS) $(SOURCES) tests/test_main.cpp -o $@

test: test_program
	./test_program

clean:
	rm -f program test_program program.exe test_program.exe

.PHONY: test clean

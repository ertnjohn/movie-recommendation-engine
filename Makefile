CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic

SOURCES = file.cpp recommendation.cpp dataset.cpp
HEADERS = graph.h dataset.h

program: $(SOURCES) main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SOURCES) main.cpp -o $@

test_program: $(SOURCES) tests/test_main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SOURCES) tests/test_main.cpp -o $@

features: $(SOURCES) features.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -pthread $(SOURCES) features.cpp -o $@

test: test_program
	./test_program

clean:
	rm -f program test_program features

.PHONY: test clean

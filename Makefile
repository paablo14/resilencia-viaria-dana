CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

all: aed_grafos test_algoritmos

aed_grafos: src/main.cpp src/algoritmos.hpp src/grafo.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp

test_algoritmos: tests/test_algoritmos.cpp src/algoritmos.hpp src/grafo.hpp
	$(CXX) $(CXXFLAGS) -o $@ tests/test_algoritmos.cpp

test: test_algoritmos
	./test_algoritmos

clean:
	rm -f aed_grafos test_algoritmos
.PHONY: all test clean

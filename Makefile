CXX      = g++
CXXFLAGS = -O2 -std=c++17 -Wall -Wextra

sim: main.cpp branch.cpp branch.h
	$(CXX) $(CXXFLAGS) -o sim main.cpp branch.cpp

clean:
	rm -f sim sim.exe

.PHONY: clean

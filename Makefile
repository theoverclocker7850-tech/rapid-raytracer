CXXFLAGS ?= -O3 -march=native

raytracer: main.cpp $(wildcard *.h)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -pthread main.cpp $(LDFLAGS) $(LDLIBS) -lz -o $@

.PHONY: test benchmark
test: raytracer
	python3 test.py

benchmark: raytracer
	python3 benchmark.py

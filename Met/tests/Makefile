# Builds and runs the Met Sandbox unit tests. These need only a C++
# compiler: no Vrui, GPU, or camera.

CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra -pedantic -std=c++11

.PHONY: test clean
test: TestMetFields
	./TestMetFields

TestMetFields: TestMetFields.cpp ../MetFields.cpp ../MetFields.h ../SyntheticField.h
	$(CXX) $(CXXFLAGS) -o $@ TestMetFields.cpp ../MetFields.cpp

clean:
	-rm -f TestMetFields

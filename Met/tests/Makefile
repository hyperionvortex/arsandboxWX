# Builds and runs the Met Sandbox unit tests. These need only a C++
# compiler: no Vrui, GPU, or camera.

CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra -pedantic -std=c++11

.PHONY: test clean
test: TestMetFields TestChallenge ScoreTarget
	./TestMetFields
	./TestChallenge

TestMetFields: TestMetFields.cpp ../MetFields.cpp ../MetFields.h ../SyntheticField.h
	$(CXX) $(CXXFLAGS) -o $@ TestMetFields.cpp ../MetFields.cpp

TestChallenge: TestChallenge.cpp ../Challenge.cpp ../Challenge.h ../MetFields.cpp ../MetFields.h ../SyntheticField.h
	$(CXX) $(CXXFLAGS) -o $@ TestChallenge.cpp ../Challenge.cpp ../MetFields.cpp

# Command-line scorer, also used by the target prep script's tests:
ScoreTarget: ScoreTarget.cpp ../Challenge.cpp ../Challenge.h ../MetFields.cpp ../MetFields.h ../SyntheticField.h
	$(CXX) $(CXXFLAGS) -o $@ ScoreTarget.cpp ../Challenge.cpp ../MetFields.cpp

clean:
	-rm -f TestMetFields TestChallenge ScoreTarget

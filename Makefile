CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude
BUILD    := build
TARGET   := mini_computer

SOURCES     := $(wildcard src/*.cpp src/*/*.cpp)
OBJECTS     := $(SOURCES:src/%.cpp=$(BUILD)/%.o)
LIB_OBJECTS := $(filter-out $(BUILD)/main.o,$(OBJECTS))

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/%.o: src/%.cpp
	mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/unit_tests: tests/unit_tests.cpp $(LIB_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: $(TARGET) $(BUILD)/unit_tests
	./$(BUILD)/unit_tests
	bash tests/run_tests.sh ./$(TARGET)

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(OBJECTS:.o=.d)

.PHONY: all test clean


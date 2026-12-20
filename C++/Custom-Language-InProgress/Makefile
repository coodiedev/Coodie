CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -g -Iinclude
TARGET   := build/btwc.exe

SRCS := src/Main.cpp src/Lexer.cpp
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp include/Lexer.hpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build:
	if not exist build mkdir build

clean:
	if exist build rmdir /S /Q build

run: $(TARGET)
	.\build\btwc.exe .\tests\Hallo.btw

.PHONY: all clean run
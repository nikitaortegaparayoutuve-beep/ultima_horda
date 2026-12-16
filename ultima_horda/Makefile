CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -flto=auto -Wall -Wextra -Wpedantic
LDFLAGS ?= -flto=auto -s
PKGS := sfml-graphics sfml-window sfml-system sfml-audio
CXXFLAGS += $(shell pkg-config --cflags $(PKGS))
LDLIBS := $(shell pkg-config --libs $(PKGS))

TARGET := ultima_horda
SRC := src/main.cpp src/core.cpp src/update.cpp src/render.cpp

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(SRC) src/game.hpp
	$(CXX) $(CXXFLAGS) $(SRC) -o $@ $(LDFLAGS) $(LDLIBS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

# Builds flashcards.exe next to anki_tool.py, using MSYS2's make and MinGW g++.
#   make          build what has changed
#   make clean    delete the build output

# g++ needs its own folder on PATH to find its DLLs
export PATH := /c/msys64/mingw64/bin:/usr/bin:$(PATH)

CXX      := g++
CXXFLAGS := -std=c++17 -g -O2 -Wall -Wextra
CPPFLAGS := -MMD -MP
# -static lets the .exe run without the MSYS2 DLLs on PATH
LDFLAGS  := -static
LDLIBS   := -lshell32

TARGET  := flashcards.exe
SOURCES := $(wildcard src/*.cpp)
OBJECTS := $(SOURCES:src/%.cpp=build/%.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.cpp Makefile | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

build:
	mkdir -p $@

clean:
	rm -rf build $(TARGET)

# which headers each object depends on, written by -MMD
-include $(OBJECTS:.o=.d)

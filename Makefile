CXX ?= g++
PKGS = sdl2 gdk-pixbuf-2.0
CPPFLAGS += $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))
ifeq ($(OS),Windows_NT)
    LDLIBS += -lopengl32
    TARGET = spline.exe
else
    LDLIBS += -lGL
    TARGET = spline
endif

$(TARGET): main.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -std=c++17 -Wall -Wextra main.cpp -o $@ $(LDLIBS)

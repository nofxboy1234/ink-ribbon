CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
CPPFLAGS := -D_POSIX_C_SOURCE=200809L -Isrc -isystem third_party/sokol -isystem third_party/stb
LDLIBS  := -lX11 -lXi -lXcursor -lGL -ldl -lpthread -lm

TARGET  := ink-ribbon
SRC     := src/main.c src/sokol_impl.c src/renderer.c src/world.c src/custom_level.c src/game.c src/ui.c
OBJ     := $(SRC:.c=.o)
DEP     := $(OBJ:.o=.d)

CXX     ?= g++
ED_CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
ED_CPPFLAGS := -Isrc -Ieditor -isystem third_party/imgui -isystem third_party/sokol -isystem third_party/sokol/util -isystem third_party/stb
ED_BIN  := ink-ribbon-editor
ED_SRC  := editor/editor_main.cpp editor/editor_sokol_impl.cpp editor/editor_ui.cpp editor/editor_render.cpp editor/editor_io.cpp
ED_OBJ  := $(ED_SRC:.cpp=.o)
ED_IMGUI_SRC := third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp
ED_IMGUI_OBJ := $(patsubst third_party/imgui/%.cpp,editor/imgui_%.o,$(ED_IMGUI_SRC))
ED_DEP  := $(ED_OBJ:.o=.d) $(ED_IMGUI_OBJ:.o=.d)

.PHONY: all clean run editor run-editor

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@ $(LDLIBS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

run: $(TARGET)
	./$(TARGET)

editor: $(ED_BIN)

$(ED_BIN): $(ED_OBJ) $(ED_IMGUI_OBJ) src/world.o src/custom_level.o
	$(CXX) $(ED_CXXFLAGS) $(ED_OBJ) $(ED_IMGUI_OBJ) src/world.o src/custom_level.o -o $@ $(LDLIBS)

editor/%.o: editor/%.cpp
	$(CXX) $(ED_CXXFLAGS) $(ED_CPPFLAGS) -MMD -MP -c $< -o $@

editor/imgui_%.o: third_party/imgui/%.cpp
	$(CXX) -std=c++17 -O2 -w $(ED_CPPFLAGS) -MMD -MP -c $< -o $@

run-editor: $(ED_BIN)
	./$(ED_BIN)

clean:
	rm -f $(OBJ) $(DEP) $(TARGET) $(ED_OBJ) $(ED_IMGUI_OBJ) $(ED_DEP) $(ED_BIN)

-include $(DEP) $(ED_DEP)

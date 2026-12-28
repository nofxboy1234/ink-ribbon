CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
CPPFLAGS := -D_POSIX_C_SOURCE=200809L -Isrc -isystem third_party/sokol -isystem third_party/stb
LDLIBS  := -lX11 -lXi -lXcursor -lGL -ldl -lpthread -lm

TARGET  := ink-ribbon
SRC     := src/main.c src/sokol_impl.c src/renderer.c src/world.c src/game.c src/ui.c
OBJ     := $(SRC:.c=.o)
DEP     := $(OBJ:.o=.d)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@ $(LDLIBS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJ) $(DEP) $(TARGET)

-include $(DEP)

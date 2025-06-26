CFLAGS = -Wall -Wextra -fPIC -std=c99 -O2
FFMPEG_DIR = ./ffmpeg

STATIC_LIB = lib/libvidframe.a

FFMPEG_LIBS = libavcodec libavformat libswscale libavutil
FFMPEG_CFLAGS = $(shell pkg-config --cflags $(FFMPEG_LIBS))
FFMPEG_LDFLAGS = $(shell pkg-config --libs $(FFMPEG_LIBS))

all: $(STATIC_LIB)

$(STATIC_LIB): src/vidframe.c include/vidframe.h
	@mkdir -p lib
	@$(CC) $(CFLAGS) $(FFMPEG_CFLAGS) -c src/vidframe.c -o lib/vidframe.o -Iinclude
	@ar rcs $(STATIC_LIB) lib/vidframe.o
	@rm lib/vidframe.o

TEST_LIBS += $(FFMPEG_LDFLAGS) -Llib -lvidframe -lm

UNAME := $(shell uname -s)
ifeq ($(UNAME),Linux)
	TEST_LIBS += -lrt
endif

test: $(STATIC_LIB) tests/tests.c tests/minunit.h
	@$(CC) $(CFLAGS) -Iinclude $(TEST_LIBS) tests/tests.c -o tests/test_runner.out
	@./tests/test_runner.out

RAYLIB_VERSION = 5.5
RAYLIB_URL = https://github.com/raysan5/raylib/archive/refs/tags/$(RAYLIB_VERSION).tar.gz
RAYLIB_DIR = example/raylib
RAYLIB_ARCHIVE = $(RAYLIB_DIR)/raylib-$(RAYLIB_VERSION).tar.gz
RAYLIB_SRC = $(RAYLIB_DIR)/raylib-$(RAYLIB_VERSION)/src
RAYLIB_LIB = $(RAYLIB_SRC)/libraylib.a

$(RAYLIB_LIB):
	@mkdir -p $(RAYLIB_DIR)
	@echo "Downloading raylib..."
	@curl -L $(RAYLIB_URL) -o $(RAYLIB_ARCHIVE)
	@tar -xf $(RAYLIB_ARCHIVE) -C $(RAYLIB_DIR)
	@echo "Compiling raylib..."
	@cd $(RAYLIB_SRC) && $(MAKE)
	
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    EXAMPLE_LDFLAGS = -framework OpenGL -framework IOKit -framework Cocoa -framework GLUT
endif

build-example: $(RAYLIB_LIB) example/main.c $(STATIC_LIB)
	@$(CC) $(CFLAGS) -Iinclude -I$(RAYLIB_SRC) -L$(RAYLIB_SRC) -lraylib $(STATIC_LIB) example/main.c -o example/example.out $(FFMPEG_LDFLAGS) $(EXAMPLE_LDFLAGS) -lm

run-example: build-example
	@./example/example.out

clean:
	@rm -rf lib/ tests/test_runner.out
	@rm -f example/example.out

clean-all: clean
	@rm -rf $(RAYLIB_DIR)

.PHONY: all clean test

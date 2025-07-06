# ==============================================================================
# libvidframe
# 
# A library for video frame extraction using FFmpeg
# ==============================================================================

CC ?= clang
CFLAGS = -Wall -Wextra -fPIC -std=c99 -O2

LIB_DIR = lib
TEST_DIR = tests
EXAMPLE_DIR = example

STATIC_LIB = $(LIB_DIR)/libvidframe.a
FFMPEG_LIBS = libavcodec libavformat libswscale libavutil
FFMPEG_CFLAGS = $(shell pkg-config --cflags $(FFMPEG_LIBS))
FFMPEG_LDFLAGS = $(shell pkg-config --libs $(FFMPEG_LIBS))

UNAME_S := $(shell uname -s)

# ==============================================================================
# Static lib build
# ==============================================================================

all: $(STATIC_LIB)

$(STATIC_LIB): vidframe.c vidframe.h
	@echo "Building libvidframe..."
	@mkdir -p $(LIB_DIR)
	@$(CC) $(CFLAGS) $(FFMPEG_CFLAGS) -c vidframe.c -o $(LIB_DIR)/vidframe.o -I.
	@ar rcs $(STATIC_LIB) $(LIB_DIR)/vidframe.o
	@rm -f $(LIB_DIR)/vidframe.o
	@echo "Library built successfully: $(STATIC_LIB)"

# ==============================================================================
# Testing
# ==============================================================================

TEST_LIBS = $(FFMPEG_LDFLAGS) -L$(LIB_DIR) -lvidframe -lm
ifeq ($(UNAME_S),Linux)
	TEST_LIBS += -lrt
endif

test: $(STATIC_LIB) $(TEST_DIR)/tests.c $(TEST_DIR)/minunit.h
	@echo "Building and running tests..."
	@$(CC) $(CFLAGS) -I. $(TEST_LIBS) $(TEST_DIR)/tests.c -o $(TEST_DIR)/test_runner.out
	@./$(TEST_DIR)/test_runner.out

# ==============================================================================
# Example using raylib
# ==============================================================================

RAYLIB_VERSION = 5.5
RAYLIB_URL = https://github.com/raysan5/raylib/archive/refs/tags/$(RAYLIB_VERSION).tar.gz
RAYLIB_DIR = $(EXAMPLE_DIR)/raylib
RAYLIB_ARCHIVE = $(RAYLIB_DIR)/raylib-$(RAYLIB_VERSION).tar.gz
RAYLIB_SRC = $(RAYLIB_DIR)/raylib-$(RAYLIB_VERSION)/src
RAYLIB_LIB = $(RAYLIB_SRC)/libraylib.a

$(RAYLIB_LIB):
	@echo "Setting up raylib..."
	@mkdir -p $(RAYLIB_DIR)
	@echo "Downloading raylib v$(RAYLIB_VERSION)..."
	@curl -L $(RAYLIB_URL) -o $(RAYLIB_ARCHIVE)
	@echo "Extracting raylib..."
	@tar -xf $(RAYLIB_ARCHIVE) -C $(RAYLIB_DIR)
	@echo "Compiling raylib..."
	@cd $(RAYLIB_SRC) && $(MAKE)

ifeq ($(UNAME_S),Darwin)
	EXAMPLE_LDFLAGS += -framework OpenGL -framework IOKit -framework Cocoa -framework GLUT
endif

build-example: $(RAYLIB_LIB) $(EXAMPLE_DIR)/main.c $(STATIC_LIB)
	@echo "Building example..."
	@$(CC) $(CFLAGS) -I. -I$(RAYLIB_SRC) -L$(RAYLIB_SRC) -lraylib $(STATIC_LIB) \
		$(EXAMPLE_DIR)/main.c -o $(EXAMPLE_DIR)/example.out $(FFMPEG_LDFLAGS) $(EXAMPLE_LDFLAGS) -lm
	@echo "Example built successfully: $(EXAMPLE_DIR)/example.out"

run-example: build-example
	@echo "Running example..."
	@./$(EXAMPLE_DIR)/example.out

# ==============================================================================
# Cleanup
# ==============================================================================

clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(LIB_DIR)/
	@rm -f $(TEST_DIR)/test_runner.out
	@rm -f $(EXAMPLE_DIR)/example.out

clean-all: clean
	@echo "Cleaning build artifacts and dependencies..."
	@rm -rf $(RAYLIB_DIR)

# ==============================================================================
# Help
# ==============================================================================

help:
	@echo "libvidframe Makefile"
	@echo ""
	@echo "Commands:"
	@echo "  all           - Build libvidframe static lib"
	@echo "  test          - Build and run tests"
	@echo "  build-example - Build the example"
	@echo "  run-example   - Build and run the example"
	@echo "  clean         - Remove build artifacts"
	@echo "  clean-all     - Remove build artifacts and dependencies"
	@echo "  help          - Show this help message"
	@echo ""
	@echo "Dependencies:"
	@echo "  - pkg-config"
	@echo "  - FFmpeg dev libraries (libavcodec, libavformat, libswscale, libavutil)"
	@echo "  - curl (for downloading raylib for the example)"

.PHONY: all test build-example run-example clean clean-all help

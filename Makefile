TARGET   ?= veil
CC       ?= gcc
MUSL_CC  ?= musl-gcc

SRC_DIR  := src
INC_DIR  := include
OBJ_DIR  := build

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)

BASE_CFLAGS := -std=c11 -I$(INC_DIR) -MMD -MP \
	           -Wall -Wextra -Werror -Wpedantic -Wshadow

DEBUG_CFLAGS   := $(BASE_CFLAGS) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
DEBUG_LDFLAGS  := -fsanitize=address,undefined

RELEASE_CFLAGS := $(BASE_CFLAGS) -O2 -DNDEBUG
STATIC_CFLAGS  := $(RELEASE_CFLAGS)
STATIC_LDFLAGS := -static

.PHONY: all debug release static test format clean

all: debug

debug: CFLAGS := $(DEBUG_CFLAGS)
debug: LDFLAGS := $(DEBUG_LDFLAGS)
debug: $(TARGET)

release: CFLAGS := $(RELEASE_CFLAGS)
release: LDFLAGS :=
release: $(TARGET)

static: CC := $(MUSL_CC)
static: CFLAGS := $(STATIC_CFLAGS)
static: LDFLAGS := $(STATIC_LDFLAGS)
static: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

test: debug
	@chmod +x tests/test_basic.sh
	./tests/test_basic.sh ./$(TARGET)

format:
	clang-format -i $(SRC_DIR)/*.c $(INC_DIR)/*.h

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

-include $(DEPS)

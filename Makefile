TARGET   ?= veil
PREFIX   ?= /usr/local
CC       ?= gcc
MUSL_CC  ?= musl-gcc

SRC_DIR  := src
INC_DIR  := include

BASE_CFLAGS := -std=c11 -I$(INC_DIR) -MMD -MP \
	           -Wall -Wextra -Werror -Wpedantic -Wshadow

DEBUG_CFLAGS   := $(BASE_CFLAGS) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
DEBUG_LDFLAGS  := -fsanitize=address,undefined

RELEASE_CFLAGS := $(BASE_CFLAGS) -O2 -DNDEBUG
STATIC_CFLAGS  := $(RELEASE_CFLAGS)
STATIC_LDFLAGS := -static -s

ifneq (,$(filter static,$(MAKECMDGOALS)))
	MODE    := static
	CC      := $(MUSL_CC)
	CFLAGS  := $(STATIC_CFLAGS)
	LDFLAGS := $(STATIC_LDFLAGS)
else ifneq (,$(filter release install,$(MAKECMDGOALS)))
	MODE    := release
	CFLAGS  := $(RELEASE_CFLAGS)
	LDFLAGS :=
else
	MODE    := debug
	CFLAGS  := $(DEBUG_CFLAGS)
	LDFLAGS := $(DEBUG_LDFLAGS)
endif

OBJ_DIR  := build/$(MODE)
SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)

.PHONY: all debug release static test install format clean

all: debug

debug: $(TARGET)

release: $(TARGET)

static: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

test: debug
	@chmod +x tests/test_basic.sh
	./tests/test_basic.sh ./$(TARGET)

install: release
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

format:
	clang-format -i $(SRC_DIR)/*.c $(INC_DIR)/*.h

clean:
	rm -rf build $(TARGET)

-include $(DEPS)

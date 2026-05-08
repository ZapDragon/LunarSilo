# factory - Lua C API exposed as a Lua library
# Build: make LUA_VERSION=5.4.8
# Or:    make LUA_VERSION=5.1.1
#        make LUA_VERSION=5.2.4
#        make LUA_VERSION=5.3.6
#        make LUA_VERSION=5.5.0

# Need extracted local lua src to build - Does not use OS-Include directories

LUA_VERSION ?= 5.4.8
LUA_DIR = /lua-$(LUA_VERSION)
LUA_INC = $(LUA_DIR)/src
LUA_LIB = $(LUA_DIR)/src

CC ?= gcc
AR ?= ar

# Platform detection
ifeq ($(OS),Windows_NT)
    SHARED_EXT = dll
    SHARED_FLAG = -shared
    PLATFORM_LIBS =
    PLATFORM_CFLAGS =
    EXE_EXT = .exe
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S),Darwin)
        SHARED_EXT = so
        SHARED_FLAG = -bundle -undefined dynamic_lookup
        PLATFORM_LIBS = -lpthread
    else
        SHARED_EXT = so
        SHARED_FLAG = -shared
        PLATFORM_LIBS = -lm -ldl -lpthread
    endif
    PLATFORM_CFLAGS = -fPIC
    EXE_EXT =
endif

CFLAGS = -O2 -Wall -Wextra -I$(LUA_INC) $(PLATFORM_CFLAGS)
LDFLAGS = $(SHARED_FLAG)

SRC = src/factory.c
OBJ = src/factory.o
TARGET = factory.$(SHARED_EXT)

.PHONY: all clean lua test info

all: lua $(TARGET)

info:
	@echo "Building factory against Lua $(LUA_VERSION)"
	@echo "  LUA_DIR  = $(LUA_DIR)"
	@echo "  LUA_INC  = $(LUA_INC)"
	@echo "  TARGET   = $(TARGET)"

# Build the target Lua version (its static lib)
lua:
	@echo "Building Lua $(LUA_VERSION)..."
ifeq ($(OS),Windows_NT)
	$(MAKE) -C $(LUA_DIR)/src -f Makefile mingw CC=$(CC)
else
    ifeq ($(UNAME_S),Darwin)
	$(MAKE) -C $(LUA_DIR) macosx CC=$(CC)
    else
	$(MAKE) -C $(LUA_DIR) linux CC=$(CC)
    endif
endif

$(OBJ): $(SRC)
	$(CC) $(CFLAGS) -c -o $@ $<

# On Windows, link against lua lib; on Unix, rely on dynamic_lookup or runtime linking
$(TARGET): $(OBJ)

ifeq ($(OS),Windows_NT)
	$(CC) $(LDFLAGS) -o $@ $< -L$(LUA_LIB) -llua$(subst .,,$(word 1,$(subst ., ,$(LUA_VERSION)))$(word 2,$(subst ., ,$(LUA_VERSION)))) $(PLATFORM_LIBS) || \
	$(CC) $(LDFLAGS) -o $@ $< -L$(LUA_LIB) -llua $(PLATFORM_LIBS)
    
else
	$(CC) $(LDFLAGS) -o $@ $< -L$(LUA_LIB) $(PLATFORM_LIBS)
    
endif

# Quick test: build Lua interpreter + factory, run a test script
test: all
	@echo "--- Running factory test ---"
	$(LUA_LIB)/lua$(EXE_EXT) test.lua

clean:
	rm -f $(OBJ) $(TARGET)
	rm -f src/*.o

distclean: clean
	$(MAKE) -C $(LUA_DIR) clean 2>/dev/null || true

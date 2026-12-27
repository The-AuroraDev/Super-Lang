# Super-Lang Makefile
# Layered build: compiler core / runtime / stdlib / cli / cmd

VERSION = 0.0.1

# Detect OS
UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)

# Tools (can be overridden for cross-compilation)
CC ?= cc
AR ?= ar
ARFLAGS = rcs

# Directories
SRC_DIR = src
BUILD_DIR = build
BIN_DIR = $(BUILD_DIR)/bin
OBJ_DIR = $(BUILD_DIR)/obj
LIB_DIR = $(BUILD_DIR)/lib

COMPILER_DIR = $(SRC_DIR)/compiler
RUNTIME_DIR = $(SRC_DIR)/runtime
STDLIB_DIR = $(SRC_DIR)/stdlib
CLI_DIR = $(SRC_DIR)/cli
CMD_DIR = $(SRC_DIR)/cmd

# Base flags
BASE_CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror \
              -Wno-unused-parameter -Wno-unused-variable \
              -I$(SRC_DIR) \
              -DVERSION=\"$(VERSION)\" \
              -MMD -MP

# Platform-specific flags
ifeq ($(UNAME_S),Linux)
    ifeq ($(UNAME_M),aarch64)
        # Native ARM64 build
        CFLAGS ?= $(BASE_CFLAGS)
        LDFLAGS ?= -lm
    else ifdef CC
        ifneq (,$(findstring aarch64,$(CC)))
            # Cross-compiling to ARM64
            CFLAGS ?= $(BASE_CFLAGS) -static
            LDFLAGS ?= -static -lm
        else
            CFLAGS ?= $(BASE_CFLAGS)
            LDFLAGS ?= -lm
        endif
    else
        CFLAGS ?= $(BASE_CFLAGS)
        LDFLAGS ?= -lm
    endif
else ifeq ($(UNAME_S),Darwin)
    # macOS doesn't support -static
    CFLAGS ?= $(BASE_CFLAGS)
    LDFLAGS ?= -lm
else ifeq ($(UNAME_S),Windows_NT)
    # Windows (MSYS2/MinGW)
    CFLAGS ?= $(BASE_CFLAGS)
    LDFLAGS ?= -lm
else
    # Default
    CFLAGS ?= $(BASE_CFLAGS)
    LDFLAGS ?= -lm
endif

# --- Layer 1: compiler core ---
ARENA_SRCS = $(COMPILER_DIR)/arena/arena.c

TOKEN_SRCS = $(COMPILER_DIR)/lexer/token.c \
             $(COMPILER_DIR)/lexer/keywords.c

LEXER_SRCS = $(COMPILER_DIR)/lexer/lexer.c

AST_SRCS = $(COMPILER_DIR)/ast/ast.c \
           $(COMPILER_DIR)/ast/ast_print.c

PARSER_SRCS = $(COMPILER_DIR)/parser/parser.c \
              $(COMPILER_DIR)/parser/parser_core.c \
              $(COMPILER_DIR)/parser/parser_type.c \
              $(COMPILER_DIR)/parser/parser_decl.c \
              $(COMPILER_DIR)/parser/parser_stmt.c \
              $(COMPILER_DIR)/parser/parser_expr.c \
              $(COMPILER_DIR)/parser/parser_core.c \
              $(COMPILER_DIR)/parser/parser_type.c \
              $(COMPILER_DIR)/parser/parser_decl.c \
              $(COMPILER_DIR)/parser/parser_stmt.c \
              $(COMPILER_DIR)/parser/parser_expr.c

SEMA_SRCS = $(COMPILER_DIR)/sema/sema.c \
            $(COMPILER_DIR)/sema/symbol_table.c \
            $(COMPILER_DIR)/sema/type_check.c \
            $(COMPILER_DIR)/sema/ownership.c

CODEGEN_SRCS = $(COMPILER_DIR)/codegen/cgen.c \
               $(COMPILER_DIR)/codegen/cgen_types.c \
               $(COMPILER_DIR)/codegen/cgen_expr.c \
               $(COMPILER_DIR)/codegen/cgen_stmt.c

DRIVER_SRCS = $(COMPILER_DIR)/driver/driver.c \
              $(COMPILER_DIR)/driver/file_util.c \
              $(COMPILER_DIR)/driver/diagnostics.c

COMPILER_SRCS = $(ARENA_SRCS) $(TOKEN_SRCS) $(LEXER_SRCS) $(AST_SRCS) \
                $(PARSER_SRCS) $(SEMA_SRCS) $(CODEGEN_SRCS) $(DRIVER_SRCS)

# --- Layer 2: runtime & stdlib (independent of compiler) ---
RUNTIME_SRCS = $(RUNTIME_DIR)/memory.c \
               $(RUNTIME_DIR)/io.c \
               $(RUNTIME_DIR)/channel.c \
               $(RUNTIME_DIR)/interface.c

STDLIB_SRCS = $(STDLIB_DIR)/fmt/fmt.c \
              $(STDLIB_DIR)/os/os.c \
              $(STDLIB_DIR)/sys/sys.c \
              $(STDLIB_DIR)/stk/stk.c \
              $(STDLIB_DIR)/math/math.c

# --- Layer 3: CLI (depends on compiler driver only) ---
CLI_SRCS = $(CLI_DIR)/cli_parse.c \
           $(CLI_DIR)/cli_execute.c \
           $(CLI_DIR)/cli_help.c

# --- Layer 4: executable entry points ---
SUPERC_OBJ = $(OBJ_DIR)/cmd/superc/main.o
SUPER_OBJ = $(OBJ_DIR)/cmd/super/main.o

# Libraries: core aggregate keeps the original libsuperc.a name for compatibility;
# cli is linked separately so the compiler core has no CLI dependency.
SUPERC_LIB = $(LIB_DIR)/libsuperc.a
CLI_LIB = $(LIB_DIR)/libsupercli.a

CORE_LIB_SRCS = $(COMPILER_SRCS) $(RUNTIME_SRCS) $(STDLIB_SRCS)
ALL_LIB_SRCS = $(CORE_LIB_SRCS) $(CLI_SRCS)
ALL_OBJS = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(ALL_LIB_SRCS))

SUPERC = $(BIN_DIR)/superc
SUPER = $(BIN_DIR)/super

# Test sources
TEST_SRCS = tests/lexer_test.c tests/parser_test.c
TEST_OBJS = $(patsubst tests/%.c,$(OBJ_DIR)/tests/%.o,$(TEST_SRCS))
TEST_BINS = $(patsubst tests/%.c,$(BIN_DIR)/%,$(TEST_SRCS))

# Default target
.PHONY: all
all: $(SUPERC) $(SUPER)

# Build static libraries by layer
$(SUPERC_LIB): $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(CORE_LIB_SRCS))
	@mkdir -p $(LIB_DIR)
	$(AR) $(ARFLAGS) $@ $^

$(CLI_LIB): $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(CLI_SRCS))
	@mkdir -p $(LIB_DIR)
	$(AR) $(ARFLAGS) $@ $^

# Build superc lexer/compiler entry
$(SUPERC): $(SUPERC_OBJ) $(SUPERC_LIB)
	@mkdir -p $(BIN_DIR)
	$(CC) -o $@ $^ $(LDFLAGS)

# Build super CLI tool
$(SUPER): $(SUPER_OBJ) $(CLI_LIB) $(SUPERC_LIB)
	@mkdir -p $(BIN_DIR)
	$(CC) -o $@ $^ $(LDFLAGS)

# Compile objects
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# Test objects
$(OBJ_DIR)/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# Test binaries
$(BIN_DIR)/%: $(OBJ_DIR)/tests/%.o $(SUPERC_LIB)
	@mkdir -p $(BIN_DIR)
	$(CC) -o $@ $^ $(LDFLAGS)

# Phony targets
.PHONY: test clean install fmt vet stdlib
.PHONY: test-lexer test-parser compile-commands help cross-help

# Run tests
test: $(TEST_BINS)
	@echo "Running tests..."
	@for test in $(TEST_BINS); do \
		echo "  Running $$test..."; \
		$$test || exit 1; \
	done
	@echo "All tests passed!"

# Run lexer tests only
test-lexer: $(BIN_DIR)/lexer_test
	@$(BIN_DIR)/lexer_test

# Run parser tests only
test-parser: $(BIN_DIR)/parser_test
	@$(BIN_DIR)/parser_test

# Build standard library
stdlib: $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(STDLIB_SRCS))

# Clean build artifacts
clean:
	rm -rf $(BUILD_DIR)

# Install to system
install: $(SUPERC) $(SUPER)
	install -d $(DESTDIR)/usr/local/bin
	install -m 755 $(SUPERC) $(DESTDIR)/usr/local/bin/superc
	install -m 755 $(SUPER) $(DESTDIR)/usr/local/bin/super
	install -d $(DESTDIR)/usr/local/include/super
	install -m 644 $(RUNTIME_DIR)/super_runtime.h $(DESTDIR)/usr/local/include/super/

# Format code (requires clang-format)
fmt:
	@find $(SRC_DIR) tests -type f \( -name '*.c' -o -name '*.h' \) | xargs clang-format -i

# Static analysis (requires cppcheck)
vet:
	@cppcheck --enable=all --std=c11 -I$(SRC_DIR) $(SRC_DIR)

# Generate compile_commands.json for LSP
compile-commands:
	@bear -- make clean all

# Show help
help:
	@echo "Super-Lang Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all           - Build superc compiler (default)"
	@echo "  test          - Run all tests"
	@echo "  test-lexer    - Run lexer tests only"
	@echo "  test-parser   - Run parser tests only"
	@echo "  stdlib        - Build standard library"
	@echo "  clean         - Remove build artifacts"
	@echo "  install       - Install to /usr/local"
	@echo "  fmt           - Format code with clang-format"
	@echo "  vet           - Static analysis with cppcheck"
	@echo "  compile-commands - Generate compile_commands.json"
	@echo "  help          - Show this help"

# Cross-compilation help
cross-help:
	@echo "Cross-compilation examples:"
	@echo "  Linux ARM64:  make CC=aarch64-linux-gnu-gcc CFLAGS='-static -std=c11 -Wall -Wextra -Wpedantic -Werror -Wno-unused-parameter -Wno-unused-variable -Isrc -DVERSION=\"$(VERSION)\"' LDFLAGS='-static -lm' clean all"
	@echo "  Windows:      make CC=x86_64-w64-mingw32-gcc clean all"

# Prevent make from deleting intermediate files
.SECONDARY: $(ALL_OBJS) $(SUPERC_OBJ) $(SUPER_OBJ) $(TEST_OBJS)

DEPS = $(ALL_OBJS:.o=.d) $(SUPERC_OBJ:.o=.d) $(SUPER_OBJ:.o=.d) $(TEST_OBJS:.o=.d)
-include $(DEPS)

CC := clang
AR := ar

BUILD_ROOT := build
BUILD_DIR := $(BUILD_ROOT)/debug

CFLAGS := @compile_flags.txt -g -O0
LDFLAGS :=

SANITIZER_FLAGS := -fsanitize=address,undefined

LIBRARY := $(BUILD_DIR)/librbtree.a
TEST_EXEC := $(BUILD_DIR)/test_rb_tree

.PHONY: all clean test sanitize release

all: $(LIBRARY)

clean:
	rm -rf $(BUILD_ROOT)

test: $(TEST_EXEC)
	./$(TEST_EXEC)

sanitize:
	$(MAKE) \
		BUILD_DIR="$(BUILD_ROOT)/sanitize" \
		CFLAGS="@compile_flags.txt -g -O1 $(SANITIZER_FLAGS) -fno-omit-frame-pointer -fno-sanitize-recover=all" \
		LDFLAGS="$(SANITIZER_FLAGS)" \
		test

release:
	$(MAKE) \
		BUILD_DIR="$(BUILD_ROOT)/release" \
		CFLAGS="@compile_flags.txt -O2 -DNDEBUG" \
		LDFLAGS="" \
		all

$(BUILD_DIR)/%.o: %.c include/rb_tree.h compile_flags.txt Makefile
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIBRARY): $(BUILD_DIR)/src/rb_tree.o
	$(AR) rcs $@ $^

$(TEST_EXEC): $(BUILD_DIR)/tests/test_rb_tree.o $(LIBRARY)
	$(CC) $(LDFLAGS) $^ -o $@

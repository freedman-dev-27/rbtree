#include "rb_tree.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))

// Keep checks active even in builds compiled with -DNDEBUG.
static const char *current_test;
static size_t step;
static int current_key;

#define CHECK(condition) do {                                               \
    if (!(condition)) {                                                     \
        fprintf(stderr, "FAIL %s, step %zu, key %d, %s line %d: %s\n",      \
                current_test, step, current_key, __func__, __LINE__,         \
                #condition);                                                \
        exit(EXIT_FAILURE);                                                 \
    }                                                                       \
} while (0)

static int compare_int(const void *a, const void *b) {
    const int left = *(const int *)a;
    const int right = *(const int *)b;
    return (left > right) - (left < right);
}

// The tree must accept any negative or positive comparison result.
static int compare_descending(const void *a, const void *b) {
    return 7 * compare_int(b, a);
}

static rb_tree *new_tree(void) {
    rb_tree *tree = rb_tree_create(compare_int);
    CHECK(tree != NULL);
    return tree;
}

static void check_tree(const rb_tree *tree, size_t expected_size) {
    const rb_validation_result result = rb_tree_validate(tree);
    if (result != RB_VALID) {
        fprintf(stderr, "FAIL %s, step %zu, key %d: %s\n",
                current_test, step, current_key, rb_tree_validation_message(result));
        exit(EXIT_FAILURE);
    }

    CHECK(rb_tree_size(tree) == expected_size);
    CHECK(rb_tree_is_empty(tree) == (expected_size == 0));
    if (expected_size == 0) {
        CHECK(rb_tree_minimum(tree) == NULL);
        CHECK(rb_tree_maximum(tree) == NULL);
    }
}

static void test_invalid_configuration(void) {
    CHECK(rb_tree_create(NULL) == NULL);
    CHECK(rb_tree_validate(NULL) == RB_INVALID_TREE);
    CHECK(!rb_tree_is_valid(NULL));
    const char *message = rb_tree_validation_message(RB_INVALID_TREE);
    CHECK(message != NULL && message[0] != '\0');
}

static void test_empty_tree(void) {
    rb_tree *tree = new_tree();
    const int key = 7;
    current_key = key;
    check_tree(tree, 0);
    CHECK(rb_tree_is_valid(tree));
    CHECK(rb_tree_search(tree, &key) == NULL);
    CHECK(rb_tree_delete(tree, &key) == 0);
    check_tree(tree, 0);
    rb_tree_destroy(tree);
}

static void test_single_node(void) {
    rb_tree *tree = new_tree();
    int value = 42;
    const int key = 42;
    current_key = key;
    CHECK(rb_tree_insert(tree, &value) == 1);
    check_tree(tree, 1);
    CHECK(rb_tree_minimum(tree) == &value);
    CHECK(rb_tree_maximum(tree) == &value);
    CHECK(rb_tree_search(tree, &key) == &value);
    CHECK(rb_tree_delete(tree, &key) == 1);
    check_tree(tree, 0);
    CHECK(rb_tree_delete(tree, &key) == 0);
    check_tree(tree, 0);
    rb_tree_destroy(tree);
}

static void test_duplicate_at_another_address(void) {
    rb_tree *tree = new_tree();
    int original = 15;
    int duplicate = 15;
    current_key = original;
    CHECK(rb_tree_insert(tree, &original) == 1);
    check_tree(tree, 1);
    CHECK(rb_tree_insert(tree, &duplicate) == 0);
    check_tree(tree, 1);
    CHECK(rb_tree_search(tree, &duplicate) == &original);
    CHECK(rb_tree_delete(tree, &duplicate) == 1);
    check_tree(tree, 0);
    rb_tree_destroy(tree);
}

static void test_clear_and_reuse(void) {
    rb_tree *tree = new_tree();
    int values[] = {10, 5, 15, 3};
    for (size_t i = 0; i < LENGTH(values); ++i) {
        step = i + 1;
        current_key = values[i];
        CHECK(rb_tree_insert(tree, &values[i]) == 1);
        check_tree(tree, i + 1);
    }
    rb_tree_clear(tree);
    check_tree(tree, 0);
    for (size_t i = 0; i < LENGTH(values); ++i) {
        CHECK(rb_tree_search(tree, &values[i]) == NULL);
    }
    rb_tree_clear(tree);
    check_tree(tree, 0);
    CHECK(rb_tree_insert(tree, &values[2]) == 1);
    check_tree(tree, 1);
    CHECK(rb_tree_search(tree, &values[2]) == &values[2]);
    rb_tree_destroy(tree);
}

static void test_independent_comparators(void) {
    rb_tree *ascending = new_tree();
    rb_tree *descending = rb_tree_create(compare_descending);
    CHECK(descending != NULL);
    int values[] = {0, INT_MAX, INT_MIN, -1, 1};

    for (size_t i = 0; i < LENGTH(values); ++i) {
        step = i + 1;
        current_key = values[i];
        CHECK(rb_tree_insert(ascending, &values[i]) == 1);
        CHECK(rb_tree_insert(descending, &values[i]) == 1);
        check_tree(ascending, i + 1);
        check_tree(descending, i + 1);
    }
    CHECK(rb_tree_minimum(ascending) == &values[2]);
    CHECK(rb_tree_maximum(ascending) == &values[1]);
    CHECK(rb_tree_minimum(descending) == &values[1]);
    CHECK(rb_tree_maximum(descending) == &values[2]);

    const int key = INT_MAX;
    current_key = key;
    CHECK(rb_tree_delete(descending, &key) == 1);
    check_tree(descending, 4);
    CHECK(rb_tree_search(descending, &key) == NULL);
    CHECK(rb_tree_minimum(descending) == &values[4]);
    rb_tree_destroy(descending);

    // The ascending tree must still be usable after destroying the other tree.
    check_tree(ascending, 5);
    CHECK(rb_tree_search(ascending, &key) == &values[1]);
    rb_tree_destroy(ascending);
}

// Use indexes for the removal order so we can replay a case with negated keys.
// Only these small examples use this helper. They fit in the presence array.
static void run_sequence(int *keys, const size_t *order, size_t count) {
    int present[8] = {0};
    CHECK(count <= LENGTH(present));
    rb_tree *tree = new_tree();

    for (size_t i = 0; i < count; ++i) {
        step = i + 1;
        current_key = keys[i];
        CHECK(rb_tree_insert(tree, &keys[i]) == 1);
        present[i] = 1;
        check_tree(tree, i + 1);
    }

    for (size_t i = 0; i < count; ++i) {
        const size_t index = order[i];
        CHECK(index < count && present[index]);
        step = count + i + 1;
        current_key = keys[index];
        CHECK(rb_tree_delete(tree, &current_key) == 1);
        present[index] = 0;
        check_tree(tree, count - i - 1);

        // Check the original object addresses as well as tree membership.
        for (size_t j = 0; j < count; ++j) {
            const int query = keys[j];
            int *expected = present[j] ? &keys[j] : NULL;
            CHECK(rb_tree_search(tree, &query) == expected);
        }
    }
    rb_tree_destroy(tree);
}

static void test_insertion_rotations(void) {
    int orders[][3] = {
        {30, 20, 10}, {10, 20, 30}, // LL and RR
        {30, 10, 20}, {10, 30, 20}  // LR and RL
    };
    const size_t removal[] = {0, 1, 2};
    for (size_t i = 0; i < LENGTH(orders); ++i) {
        run_sequence(orders[i], removal, LENGTH(removal));
    }
}

static void test_red_replacement(void) {
    int keys[] = {10, 5, 15, 3};
    const size_t removal[] = {1, 0, 2, 3}; // Delete black 5 with red child 3.
    run_sequence(keys, removal, LENGTH(keys));
}

static void test_successor_with_child(void) {
    // Deleting 10 must preserve both the successor 15 and its right child 16.
    int keys[] = {10, 5, 20, 15, 25, 16};
    const size_t removal[] = {0, 1, 2, 3, 4, 5};
    run_sequence(keys, removal, LENGTH(keys));
}

static void test_deletion_fixups(void) {
    int near_keys[] = {10, 5, 15, 12};
    int far_keys[] = {10, 5, 15, 18};
    int sibling_keys[] = {10, 5, 15, 12, 18, 20};
    const size_t order[] = {1, 0, 3, 2, 4, 5}; // Delete 5 first, or -5 in the mirror case.
    // Negating all keys reverses the order and exercises the mirrored case.
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 1) {
            for (size_t i = 0; i < LENGTH(near_keys); ++i) {
                near_keys[i] = -near_keys[i];
                far_keys[i] = -far_keys[i];
            }
            for (size_t i = 0; i < LENGTH(sibling_keys); ++i) {
                sibling_keys[i] = -sibling_keys[i];
            }
        }
        run_sequence(near_keys, order, LENGTH(near_keys));
        run_sequence(far_keys, order, LENGTH(far_keys));
        run_sequence(sibling_keys, order, LENGTH(sibling_keys));
    }
}

static void test_ordered_input(void) {
    enum { COUNT = 4096 };
    int values[COUNT];
    rb_tree *tree = new_tree();
    for (int i = 0; i < COUNT; ++i) {
        step = (size_t)i + 1;
        values[i] = i;
        current_key = i;
        CHECK(rb_tree_insert(tree, &values[i]) == 1);
        check_tree(tree, (size_t)i + 1);
        CHECK(rb_tree_minimum(tree) == &values[0]);
        CHECK(rb_tree_maximum(tree) == &values[i]);
    }
    for (int i = COUNT - 1; i >= 0; --i) {
        ++step;
        current_key = i;
        CHECK(rb_tree_delete(tree, &i) == 1);
        check_tree(tree, (size_t)i);
        if (i > 0) CHECK(rb_tree_maximum(tree) == &values[i - 1]);
    }
    rb_tree_destroy(tree);
}

// A fixed seed makes a failure reproducible on macOS and Linux.
static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_operations(void) {
    enum { COUNT = 128, STEPS = 100000 };
    uint32_t state = UINT32_C(0x5eed1234);
    rb_tree *tree = new_tree();
    int values[COUNT];
    int present[COUNT] = {0};
    for (int i = 0; i < COUNT; ++i) values[i] = i - COUNT / 2;

    for (step = 1; step <= STEPS; ++step) {
        const int index = (int)(next_random(&state) % COUNT);
        current_key = values[index];
        if (next_random(&state) & 1u) {
            CHECK(rb_tree_insert(tree, &values[index]) == !present[index]);
            present[index] = 1;
        } else {
            CHECK(rb_tree_delete(tree, &current_key) == present[index]);
            present[index] = 0;
        }

        // The independent array tells us exactly which keys should exist.
        size_t count = 0;
        int *minimum = NULL;
        int *maximum = NULL;
        for (int i = 0; i < COUNT; ++i) {
            if (present[i]) {
                ++count;
                if (minimum == NULL) minimum = &values[i];
                maximum = &values[i];
            }
        }
        check_tree(tree, count);
        CHECK(rb_tree_minimum(tree) == minimum);
        CHECK(rb_tree_maximum(tree) == maximum);
        for (int i = 0; i < COUNT; ++i) {
            const int query = i - COUNT / 2;
            int *expected = present[i] ? &values[i] : NULL;
            if (rb_tree_search(tree, &query) != expected) {
                fprintf(stderr, "FAIL step %zu after key %d, lookup of %d\n",
                        step, current_key, query);
                exit(EXIT_FAILURE);
            }
        }
    }
    rb_tree_destroy(tree);
}

static void run_test(const char *name, void (*test)(void)) {
    current_test = name;
    step = 0;
    current_key = 0;
    test();
    printf("PASS  %s\n", name);
}

int main(void) {
    run_test("Missing comparator and NULL tree validation", test_invalid_configuration);
    run_test("Empty tree", test_empty_tree);
    run_test("Single node and repeated deletion", test_single_node);
    run_test("Duplicate value at another address", test_duplicate_at_another_address);
    run_test("Clear and reuse", test_clear_and_reuse);
    run_test("Independent comparators and integer limits", test_independent_comparators);
    run_test("Four insertion rotation patterns", test_insertion_rotations);
    run_test("Red replacement", test_red_replacement);
    run_test("Successor with a right child", test_successor_with_child);
    run_test("Deletion fixups and mirrors", test_deletion_fixups);
    run_test("4096 ordered insertions and deletions", test_ordered_input);
    run_test("100000 deterministic random operations", test_random_operations);
    puts("All integer tree tests passed.");
    return EXIT_SUCCESS;
}

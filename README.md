# rbtree

A generic red-black tree for C17. It stores caller-owned objects in an ordered set and keeps insertion, lookup, and deletion logarithmic, even when keys arrive in sorted order.

You supply a comparison function. The tree handles rotations and recoloring behind an opaque `rb_tree` type. The [public header](include/rb_tree.h) and a static archive are all a client needs.

## Build and test

From the repository root, run the following commands with GNU Make, Clang, and `ar` available.

```sh
make -j4 test
make release
```

The first command builds and runs the debug tests. The second creates `build/release/librbtree.a` with `-O2 -DNDEBUG`.

| Command | Result |
| --- | --- |
| `make` | Build `build/debug/librbtree.a` with debug symbols and no optimization. |
| `make test` | Link and run `build/debug/test_rb_tree`. |
| `make sanitize` | Rebuild as needed and run tests with AddressSanitizer and UndefinedBehaviorSanitizer in `build/sanitize/`. |
| `make release` | Build the optimized static library in `build/release/`. |
| `make clean` | Remove the generated `build/` directory. |

Each configuration has its own object files. To use GCC, pass `CC=gcc` to Make. Run `make clean` before changing compilers or overriding flags within an existing configuration.

## Example

Save this as `example.c` in the repository root. A separate integer with the value `10` finds the object originally inserted from the array.

```c
#include "rb_tree.h"
#include <stdio.h>
#include <stdlib.h>

static int compare_int(const void *a, const void *b) {
    const int left = *(const int *)a;
    const int right = *(const int *)b;
    return (left > right) - (left < right);
}

int main(void) {
    int values[] = {10, 5, 15, 12};
    rb_tree *tree = rb_tree_create(compare_int);
    if (tree == NULL) {
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        rb_tree_insert(tree, &values[i]);
    }

    const int key = 10;
    int *found = rb_tree_search(tree, &key);
    if (found != NULL) {
        printf("Found %d\n", *found);
        rb_tree_delete(tree, &key);
    }

    const int *min = rb_tree_minimum(tree);
    const int *max = rb_tree_maximum(tree);
    if (min != NULL && max != NULL) {
        printf("Size %zu, min %d, max %d\n", rb_tree_size(tree), *min, *max);
    }

    rb_validation_result result = rb_tree_validate(tree);
    puts(rb_tree_validation_message(result));
    rb_tree_destroy(tree);
    return result == RB_VALID ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Compile and run the example against the release archive.

```sh
make release
clang -std=c17 -Wall -Wextra -Wpedantic -Iinclude example.c build/release/librbtree.a -o build/example
./build/example
```

Expected output

```text
Found 10
Size 3, min 5, max 15
Tree is valid
```

## Ordering and ownership

**The caller owns the values.** The tree allocates and frees its own nodes. Insertion stores the supplied pointer without copying the object. Search, minimum, and maximum return the original pointers.

- Keep each object alive and at a stable address until its entry is removed. The array in the example stays in scope until the tree is destroyed.
- Remove an object before changing a field used for ordering, then reinsert it. Other fields can change in place.
- Search and deletion accept a temporary key compatible with the comparator. The tree does not retain the key.
- If you allocated a value on the heap, you are responsible for freeing it. When deleting by a separate key, save the pointer returned by search first if you need it afterward.
- Use a valid tree and non-NULL values and keys. Some preconditions are checked with assertions, which are disabled in release builds.

The comparator must provide a consistent ordering. It returns a negative value when the first argument comes before the second, zero for equivalent keys, and a positive value when it comes after. The integer example uses comparisons to avoid overflow at `INT_MIN` and `INT_MAX`.

**Equivalent keys are duplicates.** Inserting a duplicate leaves the original pointer in the tree. For example, if you index memory blocks by size alone, two 64-byte blocks compare equal. To store both, compare size first and use a unique block offset to break ties.

## Public API

See [`include/rb_tree.h`](include/rb_tree.h) for the full declarations. Costs are worst-case for a valid tree with *n* entries, assuming constant-time comparisons.

| Operation | Result | Time |
| --- | --- | --- |
| `rb_tree_create(compare)` | New empty tree, or `NULL` if the comparator is missing. | O(1) |
| `rb_tree_insert(tree, value)` | `1` if inserted, `0` for a duplicate. | O(log n) |
| `rb_tree_search(tree, key)` | Stored pointer matching the key, or `NULL`. | O(log n) |
| `rb_tree_delete(tree, key)` | `1` if removed, `0` if absent. | O(log n) |
| `rb_tree_minimum(tree)` | First value in comparator order, or `NULL` if empty. | O(log n) |
| `rb_tree_maximum(tree)` | Last value in comparator order, or `NULL` if empty. | O(log n) |
| `rb_tree_size(tree)` | Number of entries as a `size_t`. | O(1) |
| `rb_tree_is_empty(tree)` | `1` if empty, otherwise `0`. | O(1) |
| `rb_tree_clear(tree)` | Remove all entries and keep the tree and comparator ready for reuse. | O(n) |
| `rb_tree_destroy(tree)` | Release all nodes and the tree itself. | O(n) |
| `rb_tree_validate(tree)` | `RB_VALID` or the first validation error. | O(n) |
| `rb_tree_is_valid(tree)` | `1` if valid, otherwise `0`. | O(n) |
| `rb_tree_validation_message(result)` | A static diagnostic string. Do not free it. | O(1) |

If allocation fails, the current implementation reports the error and calls `abort()`.

## Checking invariants

Use `rb_tree_is_valid` when a test only needs a yes-or-no answer. Use `rb_tree_validate` for a diagnosis. **`RB_VALID` equals zero**, so compare the result explicitly.

```c
rb_validation_result result = rb_tree_validate(tree);
if (result != RB_VALID) {
    fprintf(stderr, "%s\n", rb_tree_validation_message(result));
}
```

The validator checks the comparator, root color, parent links,
red parent-child pairs, strict key ordering, equal black heights,
and the stored size. It traverses the tree, so validating after
every update adds linear work to that update.

## Tests and implementation

The [integer test suite](tests/test_rb_tree.c) uses only the public API. It exercises insertion rotations, mirrored deletion cases, duplicate keys, integer limits, and independent comparators. It also inserts 4,096 ordered keys and removes them in reverse order.

The randomized test uses a fixed seed. After each of 100,000 operations it checks the tree against an independent array of expected keys, including the addresses of surviving objects. A failure at a given step can be reproduced by rerunning the test.

For the balancing algorithms, see [`src/rb_tree.c`](src/rb_tree.c). The [deletion diagrams](diagrams/deletion.excalidraw) illustrate how rotations and recoloring restore equal black heights.

## Memory layout and pointer tagging

The implementation stores the parent pointer and node color in
a single `uintptr_t` field using pointer tagging.

The least significant bit encodes the node color.

- `0` — Red
- `1` — Black

The remaining bits preserve the parent address. Internal helper
functions handle encoding and decoding transparently.

### Memory footprint

Measured on Apple Silicon (ARM64) using Clang.

| Implementation | Node size |
| --- | ---: |
| Original implementation | 48 bytes |
| Without the unused next pointer | 40 bytes |
| With pointer tagging | 32 bytes |

These changes reduce node storage by approximately 33.3%,
excluding allocator overhead.

### Portability

The implementation requires `uintptr_t` and assumes that
node pointers have a zero least significant bit when converted
to integers, including the representation used for a NULL parent.

Compile-time assertions enforce the minimum node alignment
and the numeric representation of node colors.

Pointer tagging relies on platform-specific pointer representation
and is not universally portable across all C17 implementations.

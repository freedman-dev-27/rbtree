#ifndef RB_TREE_H
#define RB_TREE_H

#include <stddef.h>

typedef struct rb_tree rb_tree;

typedef int (*rb_compare_fn) (const void *, const void *);

typedef enum {
    RB_VALID,
    RB_INVALID_TREE,
    RB_INVALID_COMPARATOR,
    RB_INVALID_ROOT_COLOR,
    RB_INVALID_PARENT_POINTER,
    RB_INVALID_NODE_COLOR,
    RB_RED_RED_VIOLATION,
    RB_BLACK_HEIGHT_MISMATCH,
    RB_BST_ORDERING_VIOLATION,
    RB_SIZE_MISMATCH
} rb_validation_result;

rb_tree *rb_tree_create(rb_compare_fn comparator);

void rb_tree_destroy(rb_tree *tree);

void rb_tree_clear(rb_tree *tree);

int rb_tree_insert(rb_tree *tree, void *value);

int rb_tree_delete(rb_tree *tree, const void *value);

void *rb_tree_search(const rb_tree *tree, const void *value);

void *rb_tree_minimum(const rb_tree *tree);

void *rb_tree_maximum(const rb_tree *tree);

size_t rb_tree_size(const rb_tree *tree);

int rb_tree_is_empty(const rb_tree *tree);

rb_validation_result rb_tree_validate(const rb_tree *tree);

const char *rb_tree_validation_message(rb_validation_result result);

int rb_tree_is_valid(const rb_tree *tree);

#endif

#include "rb_tree.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

#define ERROR(...) \
    do { \
        fprintf(stderr, "[ERROR]\nFILE: %s\nLINE: %d\nFUNCTION: %s\n", \
                __FILE__, __LINE__, __func__); \
        fprintf(stderr, __VA_ARGS__); \
        fputc('\n', stderr); \
    } while (0)

typedef enum {
    RB_RED = 0,
    RB_BLACK = 1
} rb_color;

typedef struct rb_tree_node rb_tree_node;

struct rb_tree_node {
    uintptr_t       parent_color;
    rb_tree_node    *left,
                    *right;
    void*           value;
};

_Static_assert(
    _Alignof(rb_tree_node) >= 2,
    "Pointer tagging requires at least 2-byte alignment"
);

_Static_assert(
    RB_RED == 0 && RB_BLACK == 1,
    "Pointer tagging requires RED = 0 and BLACK = 1"
);

struct rb_tree{
    rb_tree_node    *root;
    size_t          size;
    rb_compare_fn   comparator;
};

static void *xmalloc(const size_t size) {
    void *ptr = malloc(size);

    if (ptr == NULL) {
        ERROR("Couldn't allocate %zu bytes.", size);
        abort();
    }

    return ptr;
}

static rb_tree_node *create_node(rb_tree_node *parent, const rb_color color, void *value) {
    rb_tree_node *node = xmalloc(sizeof(rb_tree_node));

    *node = (rb_tree_node){
        .parent_color = (uintptr_t)parent | color,
        .left = NULL,
        .right = NULL,
        .value = value
    };

    return node;
}

static void destroy_node(rb_tree_node *node) {
    if (node == NULL) {
        return;
    }

    destroy_node(node->left);
    destroy_node(node->right);

    free(node);
}

static rb_color get_color(const rb_tree_node *node) {
    return (rb_color)node->parent_color & 1;
}

static rb_tree_node *get_parent(const rb_tree_node *node) {
    return (rb_tree_node *)(node->parent_color & ~(uintptr_t)1);
}

static void set_color(rb_tree_node *node, rb_color color) {
    node->parent_color = (node->parent_color & ~(uintptr_t)1) | color;
}

static void set_parent(rb_tree_node *node, rb_tree_node *parent) {
    node->parent_color = (uintptr_t)parent | get_color(node);
}

static rb_tree_node *minimum(rb_tree_node *node) {
    if (node == NULL) return NULL;

    if (node->left == NULL) {
        return node;
    }

    return minimum(node->left);
}

static rb_tree_node *maximum(rb_tree_node *node) {
    if (node == NULL) return NULL;

    if (node->right == NULL) {
        return node;
    }

    return maximum(node->right);
}

static rb_tree_node *search(rb_tree_node *node, const void *value, rb_compare_fn comparator) {
    if (node == NULL) {
        return NULL;
    }
    int result = comparator(value, node->value);

    if (result == 0) {
        return node;
    }

    if (result < 0) {
        return search(node->left, value, comparator);
    }

    return search(node->right, value, comparator);
}

static void rotate_left(rb_tree *tree, rb_tree_node *node) {
    if (node->right == NULL) {
        return;
    }

    rb_tree_node *new_root = node->right;
    node->right = node->right->left;

    if (node->right != NULL) {
        set_parent(node->right, node);
    }

    rb_tree_node *parent = get_parent(node);

    if (parent == NULL) {
        tree->root = new_root;
    } else if (parent->left == node) {
        parent->left = new_root;
    } else {
        parent->right = new_root;
    }

    set_parent(new_root, parent);
    new_root->left = node;
    set_parent(node, new_root);
}

static void rotate_right(rb_tree *tree, rb_tree_node *node) {
    if (node->left == NULL) {
        return;
    }

    rb_tree_node *new_root = node->left;
    node->left = node->left->right;

    if (node->left != NULL) {
        set_parent(node->left, node);
    }

    rb_tree_node *parent = get_parent(node);

    if (parent == NULL) {
        tree->root = new_root;
    } else if (parent->right == node) {
        parent->right = new_root;
    } else {
        parent->left = new_root;
    }

    set_parent(new_root, parent);
    new_root->right = node;
    set_parent(node, new_root);
}

static rb_tree_node *insert_node(rb_tree_node *node, void *value, rb_compare_fn comparator) {
    int result = comparator(value, node->value);

    if (result < 0) {
        if (node->left == NULL) {
            node->left = create_node(node, RB_RED, value);
            return node->left;
        }
        return insert_node(node->left, value, comparator);
    }

    if (result > 0) {
        if (node->right == NULL) {
            node->right = create_node(node, RB_RED, value);
            return node->right;
        }
        return insert_node(node->right, value, comparator);
    }

    return NULL;
}

static int is_black(const rb_tree_node *node) {
    return node == NULL || get_color(node) == RB_BLACK;
}

static int is_red(const rb_tree_node *node) {
    return !is_black(node);
}

static void rebalance_after_insertion(rb_tree *tree, rb_tree_node *node) {
    rb_tree_node *parent = get_parent(node);

    if (parent == NULL) {
        set_color(node, RB_BLACK);
        return;
    }

    if (is_black(parent)) {
        return;
    }

    rb_tree_node* grandparent = get_parent(parent);

    assert(grandparent != NULL);

    const int parent_is_right = grandparent->right == parent;

    rb_tree_node *uncle = parent_is_right ? grandparent->left : grandparent->right;

    if (is_red(uncle)) {
        set_color(parent, RB_BLACK);
        
        set_color(uncle, RB_BLACK);

        set_color(grandparent, RB_RED);

        rebalance_after_insertion(tree, grandparent);

        return;
    }

    const int node_is_right = parent->right == node;

    if (parent_is_right == node_is_right) {
        set_color(parent, RB_BLACK);
        set_color(grandparent, RB_RED);

        if (parent_is_right) {
            rotate_left(tree, grandparent);
        } else {
            rotate_right(tree, grandparent);
        }
        return;
    }

    set_color(node, RB_BLACK);
    set_color(grandparent, RB_RED);

    if (node_is_right) {
        rotate_left(tree, parent);
        rotate_right(tree, grandparent);
    } else {
        rotate_right(tree, parent);
        rotate_left(tree, grandparent);
    }
}

static void rebalance_after_deletion(
    rb_tree *tree,
    rb_tree_node *node,
    rb_tree_node *parent
) {
    if (is_red(node)) {
        set_color(node, RB_BLACK);
        return;
    }

    if (parent == NULL) {
        return;
    }

    const int node_is_right = parent->right == node;

    rb_tree_node *sibling = node_is_right
                          ? parent->left
                          : parent->right;

    assert(sibling != NULL);

    // Case 1: Red sibling
    if (is_red(sibling)) {
        set_color(sibling, RB_BLACK);
        set_color(parent, RB_RED);

        if (node_is_right) {
            rotate_right(tree, parent);
        } else {
            rotate_left(tree, parent);
        }

        rebalance_after_deletion(tree, node, parent);
        return;
    }

    rb_tree_node *near_child = node_is_right
                             ? sibling->right
                             : sibling->left;

    rb_tree_node *far_child = node_is_right
                            ? sibling->left
                            : sibling->right;

    // Case 2: Black sibling with two black children
    if (is_black(near_child) && is_black(far_child)) {
        set_color(sibling, RB_RED);

        rebalance_after_deletion(tree, parent, get_parent(parent));
        return;
    }

    // Case 3: Black sibling with a red near child
    // and a black far child
    if (is_black(far_child)) {
        set_color(sibling, RB_RED);
        set_color(near_child, RB_BLACK);

        if (node_is_right) {
            rotate_left(tree, sibling);
        } else {
            rotate_right(tree, sibling);
        }

        rebalance_after_deletion(tree, node, parent);
        return;
    }

    // Case 4: Black sibling with a red far child
    set_color(sibling, get_color(parent));
    set_color(parent, RB_BLACK);
    set_color(far_child, RB_BLACK);

    if (node_is_right) {
        rotate_right(tree, parent);
    } else {
        rotate_left(tree, parent);
    }
}

static size_t black_height(const rb_tree_node *node) {
    if (node == NULL) {
        return 1;
    }

    const size_t left_height = black_height(node->left);

    if (left_height == 0) {
        return 0;
    }

    const size_t right_height = black_height(node->right);

    if (left_height != right_height) {
        return 0;
    }

    const size_t acc = get_color(node) == RB_RED ? 0 : 1;

    return acc + left_height;
}

static int validate_red_nodes(const rb_tree_node *node) {
    if (node == NULL) {
        return 1;
    }

    if (get_color(node) == RB_RED) {
        if (!is_black(node->left) || !is_black(node->right)) {
            return 0;
        }
    }

    return validate_red_nodes(node->left) && validate_red_nodes(node->right);
}

static int validate_parent_pointers(const rb_tree_node *node, const rb_tree_node *expected_parent) {
    if (node == NULL) {
        return 1;
    }

    if (get_parent(node) != expected_parent) {
        return 0;
    }

    return validate_parent_pointers(node->left, node) &&
           validate_parent_pointers(node->right, node);
}

static int validate_bst_ordering(const rb_tree_node *node, const void *min, const void *max, rb_compare_fn comparator) {
    if (node == NULL) {
        return 1;
    }

    if (node->value == NULL) {
        return 0;
    }

    if ((min != NULL && comparator(node->value, min) <= 0) ||
        (max != NULL && comparator(node->value, max) >= 0)) {
        return 0;
    }

    return validate_bst_ordering(node->left, min, node->value, comparator) &&
           validate_bst_ordering(node->right, node->value, max, comparator);
}

static size_t count_nodes(const rb_tree_node *node) {
    if (node == NULL) {
        return 0;
    }

    const size_t left = count_nodes(node->left);
    const size_t right = count_nodes(node->right);

    return 1 + left + right;
}

rb_tree *rb_tree_create(rb_compare_fn comparator) {
    if (comparator == NULL) {
        return NULL;
    }

    rb_tree *tree = xmalloc(sizeof(rb_tree));
    *tree = (rb_tree){.comparator = comparator };

    return tree;
}

void rb_tree_clear(rb_tree *tree) {
    if(tree == NULL) {
        return;
    }

    destroy_node(tree->root);

    tree->root = NULL;
    tree->size = 0;
}

void rb_tree_destroy(rb_tree *tree) {
    rb_tree_clear(tree);
    free(tree);
}

size_t rb_tree_size(const rb_tree *tree) {
    assert(tree != NULL);

    return tree->size;
}

int rb_tree_is_empty(const rb_tree *tree) {
    assert(tree != NULL);

    return tree->size == 0;
}

void *rb_tree_minimum(const rb_tree *tree) {
    assert(tree != NULL);

    const rb_tree_node *node = minimum(tree->root);

    return node != NULL ? node->value : NULL;
}

void *rb_tree_maximum(const rb_tree *tree) {
    assert(tree != NULL);

    const rb_tree_node *node = maximum(tree->root);

    return node != NULL ? node->value : NULL;
}

void *rb_tree_search(const rb_tree *tree, const void *value) {
    assert(tree != NULL);
    assert(value != NULL);

    rb_tree_node *node = search(tree->root, value, tree->comparator);

    return node != NULL ? node->value : NULL;
}

int rb_tree_insert(rb_tree *tree, void *value) {
    assert(tree != NULL);
    assert(value != NULL);

    if (tree->root == NULL) {
        tree->root = create_node(NULL, RB_BLACK, value);
        tree->size++;
        return 1;
    }

    rb_tree_node* inserted_node = insert_node(tree->root, value, tree->comparator);

    if (inserted_node != NULL) {
        rebalance_after_insertion(tree, inserted_node);
        tree->size++;
        return 1;
    }

    return 0;
}

int rb_tree_delete(rb_tree *tree, const void *value) {
    assert(tree != NULL);
    assert(value != NULL);

    rb_tree_node *deletion = search(tree->root, value, tree->comparator);

    if (deletion == NULL) {
        return 0;
    }

    if (deletion->left != NULL && deletion->right != NULL) {
        rb_tree_node *successor = minimum(deletion->right);
        deletion->value = successor->value;
        deletion = successor;
    }

    rb_tree_node *parent = get_parent(deletion);

    rb_tree_node *child = deletion->left != NULL
                        ? deletion->left
                        : deletion->right;

    if (parent == NULL) {
        tree->root = child;
    } else if (parent->left == deletion) {
        parent->left = child;
    } else {
        parent->right = child;
    }

    if (child != NULL) {
        set_parent(child, parent);
    }

    if (is_black(deletion)) {
        rebalance_after_deletion(tree, child, parent);
    }

    free(deletion);
    tree->size--;

    return 1;
}

rb_validation_result rb_tree_validate(const rb_tree *tree) {
    if (tree == NULL) {
        return RB_INVALID_TREE;
    }

    if (tree->comparator == NULL) {
        return RB_INVALID_COMPARATOR;
    }

    const rb_tree_node *root = tree->root;
    if (root == NULL) {
        return tree->size == 0 ? RB_VALID : RB_SIZE_MISMATCH;
    }

    if (get_color(root) != RB_BLACK) {
        return RB_INVALID_ROOT_COLOR;
    }

    // Check links before running the other recursive traversals.
    if (!validate_parent_pointers(root, NULL)) {
        return RB_INVALID_PARENT_POINTER;
    }

    if (!validate_red_nodes(root)) {
        return RB_RED_RED_VIOLATION;
    }

    if (!validate_bst_ordering(root, NULL, NULL, tree->comparator)) {
        return RB_BST_ORDERING_VIOLATION;
    }

    if (black_height(root) == 0) {
        return RB_BLACK_HEIGHT_MISMATCH;
    }

    if (count_nodes(root) != tree->size) {
        return RB_SIZE_MISMATCH;
    }

    return RB_VALID;
}

const char *rb_tree_validation_message(rb_validation_result result) {
    switch (result) {
        case RB_VALID:
            return "Tree is valid";
        case RB_INVALID_TREE:
            return "Tree is NULL";
        case RB_INVALID_COMPARATOR:
            return "Comparator is NULL";
        case RB_INVALID_ROOT_COLOR:
            return "Root must be black";
        case RB_INVALID_PARENT_POINTER:
            return "A parent pointer is incorrect";
        case RB_RED_RED_VIOLATION:
            return "A red node has a red child";
        case RB_BLACK_HEIGHT_MISMATCH:
            return "Paths have different black heights";
        case RB_BST_ORDERING_VIOLATION:
            return "A value is NULL, duplicated, or out of order";
        case RB_SIZE_MISMATCH:
            return "Stored size differs from the node count";
        default:
            return "Unknown validation result";
    }
}

int rb_tree_is_valid(const rb_tree *tree) {
    return rb_tree_validate(tree) == RB_VALID;
}

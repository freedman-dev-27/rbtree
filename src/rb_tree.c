#include "rb_tree.h"

#include <assert.h>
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
    RB_RED,
    RB_BLACK
} rb_color;

typedef struct rb_tree_node rb_tree_node;

struct rb_tree_node {
    rb_color        color;
    rb_tree_node    *left,
                    *right,
                    *parent,
                    *next;
    void*           value;
};

struct rb_tree{
    rb_tree_node    *root;
    size_t          size;
    rb_compare_fn   comparator;
};

typedef struct {
    rb_tree_node    *head,
                    *tail;
} in_order_list;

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
        .color = color,
        .left = NULL,
        .right = NULL,
        .parent = parent,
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
        node->right->parent = node;
    }

    if (node->parent == NULL) {
        tree->root = new_root;
    } else if (node->parent->left == node) {
        node->parent->left = new_root;
    } else {
        node->parent->right = new_root;
    }

    new_root->parent = node->parent;
    new_root->left = node;
    node->parent = new_root;
}

static void rotate_right(rb_tree *tree, rb_tree_node *node) {
    if (node->left == NULL) {
        return;
    }

    rb_tree_node *new_root = node->left;
    node->left = node->left->right;

    if (node->left != NULL) {
        node->left->parent = node;
    }

    if (node->parent == NULL) {
        tree->root = new_root;
    } else if (node->parent->right == node) {
        node->parent->right = new_root;
    } else {
        node->parent->left = new_root;
    }

    new_root->parent = node->parent;
    new_root->right = node;
    node->parent = new_root;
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

static void rebalance_after_insertion(rb_tree *tree, rb_tree_node *node) {
    if (node->parent == NULL) {
        node->color = RB_BLACK;
        return;
    }

    if (node->parent->color == RB_BLACK) {
        return;
    }

    rb_tree_node* parent = node->parent;
    rb_tree_node* grandparent = parent->parent;

    assert(grandparent != NULL);

    const int parent_is_right = grandparent->right == parent;

    rb_tree_node *uncle = parent_is_right ? grandparent->left : grandparent->right;

    if (uncle != NULL && uncle->color == RB_RED) {
        parent->color = RB_BLACK;

        uncle->color = RB_BLACK;

        grandparent->color = RB_RED;

        rebalance_after_insertion(tree, grandparent);

        return;
    }

    const int node_is_right = parent->right == node;

    if (parent_is_right == node_is_right) {
        parent->color = RB_BLACK;
        grandparent->color = RB_RED;

        if (parent_is_right) {
            rotate_left(tree, grandparent);
        } else {
            rotate_right(tree, grandparent);
        }
        return;
    }

    node->color = RB_BLACK;
    grandparent->color = RB_RED;

    if (node_is_right) {
        rotate_left(tree, parent);
        rotate_right(tree, grandparent);
    } else {
        rotate_right(tree, parent);
        rotate_left(tree, grandparent);
    }
}

static int is_black(const rb_tree_node *node) {
    return node == NULL || node->color == RB_BLACK;
}

static void rebalance_after_deletion(
    rb_tree *tree,
    rb_tree_node *node,
    rb_tree_node *parent
) {
    if (node != NULL && node->color == RB_RED) {
        node->color = RB_BLACK;
        return;
    }

    if (parent == NULL) {
        return;
    }

    const int node_is_right = parent->right == node;

    rb_tree_node* sibling = node_is_right
                            ? parent->left
                            : parent->right;
    assert(sibling != NULL);

    rb_tree_node* near_child = node_is_right
                            ? sibling->right
                            : sibling->left;

    rb_tree_node* far_child = node_is_right
                            ? sibling->left
                            : sibling->right;

    if (sibling->color == RB_BLACK) {

        if (is_black(near_child) && is_black(far_child)) {
            sibling->color = RB_RED;
            rebalance_after_deletion(tree, parent, parent->parent);
            return;
        }

        if(!is_black(far_child)) {
            sibling->color = parent->color;
            parent->color = RB_BLACK;
            far_child->color = RB_BLACK;

            if(node_is_right) {
                rotate_right(tree, parent);
            } else {
                rotate_left(tree, parent);
            }
            return;
        }

        if (is_black(far_child)) {
            sibling->color = RB_RED;
            near_child->color = RB_BLACK;

            if(node_is_right) {
                rotate_left(tree, sibling);
            } else {
                rotate_right(tree, sibling);
            }
            rebalance_after_deletion(tree, node, parent);
            return;
        }
    }

    if (sibling->color == RB_RED) {
        sibling->color = RB_BLACK;
        parent->color = RB_RED;

        if (node_is_right) {
            rotate_right(tree, parent);
        } else {
            rotate_left(tree, parent);
        }

        rebalance_after_deletion(tree, node, parent);
        return;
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

    const size_t acc = node->color == RB_RED ? 0 : 1;

    return acc + left_height;
}

static int validate_red_nodes(const rb_tree_node *node) {
    if (node == NULL) {
        return 1;
    }

    if (node->color == RB_RED) {
        if (node->left != NULL && node->left->color == RB_RED) {
            return 0;
        }

        if (node->right != NULL && node->right->color == RB_RED) {
            return 0;
        }
    }

    return validate_red_nodes(node->left) && validate_red_nodes(node->right);
}

static int validate_parent_pointers(const rb_tree_node *node, const rb_tree_node *expected_parent) {
    if (node == NULL) {
        return 1;
    }

    if (node->parent != expected_parent) {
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

static int validate_node_colors(const rb_tree_node *node) {
    if (node == NULL) {
        return 1;
    }

    if (node->color != RB_RED && node->color != RB_BLACK) {
        return 0;
    }

    return validate_node_colors(node->left) &&
           validate_node_colors(node->right);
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

    rb_tree_node *child = deletion->left != NULL
                           ? deletion->left
                           : deletion->right;

    if (deletion->parent == NULL) {
        tree->root = child;
    } else if (deletion->parent->left == deletion) {
        deletion->parent->left = child;
    } else {
        deletion->parent->right = child;
    }

    if (child != NULL) {
        child->parent = deletion->parent;
    }

    if(deletion->color == RB_BLACK) {
        rebalance_after_deletion(tree, child, deletion->parent);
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

    if (root->color != RB_BLACK) {
        return RB_INVALID_ROOT_COLOR;
    }

    // Check links before running the other recursive traversals.
    if (!validate_parent_pointers(root, NULL)) {
        return RB_INVALID_PARENT_POINTER;
    }

    if (!validate_node_colors(root)) {
        return RB_INVALID_NODE_COLOR;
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
        case RB_INVALID_NODE_COLOR:
            return "A node has an invalid color";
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

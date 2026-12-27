#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>

#define TODO() \
    do { \
        fprintf(stderr, "%s:%d: TODO: '%s' function is not implemented yet.\n",\
                __FILE__, __LINE__, __func__); \
        abort(); \
    } while(0)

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
    int             value;
};

typedef struct {
    rb_tree_node    *root;
    size_t          size;
} rb_tree;

typedef struct {
    rb_tree_node    *head,
                    *tail;
} in_order_list;

static void add(in_order_list *list, rb_tree_node *node) {
    node->next = NULL;
    if (list->head == NULL)
        list->head = node;
    else
        list->tail->next = node;
    list->tail = node;
}

static void *xmalloc(const size_t size) {
    void *ptr = malloc(size);

    if (ptr == NULL) {
        ERROR("Couldn't allocate %zu bytes for tree node.", size);
        abort();
    }

    return ptr;
}

static rb_tree_node *create_node(rb_tree_node *parent, const rb_color color, const int value) {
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

static rb_tree_node *insert_node(rb_tree_node *node, const int value) {
    if (node->value > value) {
        if (node->left == NULL) {
            node->left = create_node(node, RB_RED, value);
            return node->left;
        }
        return insert_node(node->left, value);
    }

    if (node->value < value) {
        if (node->right == NULL) {
            node->right = create_node(node, RB_RED, value);
            return node->right;
        }
        return insert_node(node->right, value);
    }

    return NULL;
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

static void in_order(in_order_list *list, rb_tree_node *node) {
    if (node == NULL) {
        return;
    }

    in_order(list, node->left);
    add(list, node);
    in_order(list, node->right);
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

static int insert(rb_tree *tree, const int value) {
    if (tree->root == NULL) {
        tree->root = create_node(NULL, RB_BLACK, value);
        tree->size++;
        return 1;
    }

    rb_tree_node* inserted_node = insert_node(tree->root, value);

    if (inserted_node != NULL) {
        rebalance_after_insertion(tree, inserted_node);
        tree->size++;
        return 1;
    }

    return 0;
}

static rb_tree_node *search(rb_tree_node *node, const int value) {
    if (node == NULL) {
        return NULL;
    }

    if (node->value == value) {
        return node;
    }

    if (node->value > value) {
        return search(node->left, value);
    }

    return search(node->right, value);
}

static void destroy_node(rb_tree_node *node) {
    if (node == NULL) {
        return;
    }

    destroy_node(node->left);
    destroy_node(node->right);

    free(node);
}

static void destroy(rb_tree *tree) {
    if (tree == NULL) {
        ERROR("BTree is NULL.");
        abort();
    }

    destroy_node(tree->root);

    tree->root = NULL;
    tree->size = 0;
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

    rb_tree_node* sibiling = node_is_right 
                            ? parent->left 
                            : parent->right;
    
    assert(sibiling != NULL);

    if (sibiling->color == RB_BLACK) {

        if (is_black(sibiling->left) && is_black(sibiling->right)) {
            sibiling->color = RB_RED;
            rebalance_after_deletion(tree, parent, parent->parent);    
        }
    }

}

static void delete(rb_tree *tree, const int value) {
    if (tree == NULL) {
        return;
    }

    rb_tree_node *deletion = search(tree->root, value);

    if (deletion == NULL) {
        return;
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

static int validate_bst_ordering(const rb_tree_node *node, const int64_t min, const int64_t max) {
    if (node == NULL) {
        return 1;
    }

    if (min >= node->value || node->value >= max) {
        return 0;
    }

    return validate_bst_ordering(node->left, min, node->value) &&
           validate_bst_ordering(node->right, node->value, max);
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

static int rb_tree_is_valid(const rb_tree *tree) {
    if (tree == NULL) {
        return 0;
    }

    if (tree->root == NULL) {
        return tree->size == 0;
    }

    if (tree->root->color == RB_RED) {
        return 0;
    }

    const int result =
        validate_parent_pointers(tree->root, NULL) &&
        validate_node_colors(tree->root) &&
        validate_red_nodes(tree->root) &&
        validate_bst_ordering(tree->root, INT64_MIN, INT64_MAX);

    if (result == 0) {
        return 0;
    }

    return black_height(tree->root) > 0 &&
        count_nodes(tree->root) == tree->size;
}

static void test_red_replacement(void) {
    rb_tree tree = {0};

    insert(&tree, 10);
    insert(&tree, 5);
    insert(&tree, 15);
    insert(&tree, 3);

    assert(rb_tree_is_valid(&tree));

    delete(&tree, 5);

    assert(tree.size == 3);
    assert(search(tree.root, 5) == NULL);
    assert(tree.root->left->value == 3);
    assert(tree.root->left->color == RB_BLACK);
    assert(rb_tree_is_valid(&tree));

    destroy(&tree);
}

int main(const int argc, char **argv) {
    test_red_replacement();

    const int values[] = {12, 10, 15, 8, 11, 13, 17, 7, 6, 10};
    const size_t count = argc > 1
        ? (size_t)(argc - 1)
        : sizeof(values) / sizeof(values[0]);

    rb_tree tree = {0};

    puts("  Step         Key  Result            Root    Size    Black height");

    for (size_t i = 0; i < count; ++i) {
        int key;

        if (argc > 1) {
            char *end;
            errno = 0;

            const long parsed = strtol(argv[i + 1], &end, 10);

            if (errno == ERANGE || end == argv[i + 1] || *end != '\0' ||
                parsed < INT_MIN || parsed > INT_MAX) {
                ERROR("Expected an integer, got '%s'.", argv[i + 1]);
                destroy(&tree);
                return EXIT_FAILURE;
            }

            key = (int)parsed;
        } else {
            key = values[i];
        }

        const int expected = search(tree.root, key) == NULL;
        const size_t old_size = tree.size;
        const int inserted = insert(&tree, key);

        if (inserted != expected ||
            tree.size != old_size + (size_t)expected ||
            !rb_tree_is_valid(&tree) ||
            search(tree.root, key) == NULL) {
            ERROR("Step %zu failed for key %d (insert returned %d, size %zu).",
                  i + 1, key, inserted, tree.size);
            return EXIT_FAILURE;
        }

        printf("%6zu %11d  %-9s  %11d %7zu %15zu\n",
               i + 1,
               key,
               inserted ? "inserted" : "duplicate",
               tree.root->value,
               tree.size,
               black_height(tree.root));
    }

    in_order_list list = {0};
    in_order(&list, tree.root);

    puts("\nIn order (B = black, R = red)");

    for (const rb_tree_node *p = list.head; p != NULL; p = p->next) {
        printf("  %d(%c)", p->value, p->color == RB_BLACK ? 'B' : 'R');
    }

    printf("\nMin = %d, max = %d\n",
           minimum(tree.root)->value,
           maximum(tree.root)->value);

    destroy(&tree);

    if (tree.root != NULL || tree.size != 0 || !rb_tree_is_valid(&tree)) {
        ERROR("Expected an empty tree after destroy().");
        return EXIT_FAILURE;
    }

    // Insertion and balancing tests.
    const struct {
        const char *name;
        int keys[8];
        size_t length;
        int expected_root;
    } cases[] = {
        {"LL",          {30, 20, 10},                  3, 20},
        {"RR",          {10, 20, 30},                  3, 20},
        {"LR",          {30, 10, 20},                  3, 20},
        {"RL",          {10, 30, 20},                  3, 20},
        {"Red uncle",   {10, 5, 15, 3},                4, 10},
        {"Propagation", {1, 2, 3, 4, 5, 6, 7, 8},       8,  4},
        {"Int limits",  {0, INT_MIN, INT_MAX, -1, 1},  5,  0}
    };

    puts("\nInsertion tests");

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        for (size_t j = 0; j < cases[i].length; ++j) {
            const int key = cases[i].keys[j];
            const int inserted = insert(&tree, key);

            if (!inserted ||
                !rb_tree_is_valid(&tree) ||
                tree.size != j + 1 ||
                search(tree.root, key) == NULL) {
                ERROR("%s failed at step %zu for key %d.",
                      cases[i].name, j + 1, key);
                return EXIT_FAILURE;
            }

            const int repeated = insert(&tree, key);

            if (repeated || tree.size != j + 1 || !rb_tree_is_valid(&tree)) {
                ERROR("%s failed on duplicate key %d.", cases[i].name, key);
                return EXIT_FAILURE;
            }
        }

        if (tree.root->value != cases[i].expected_root) {
            ERROR("%s expected root %d, got %d.",
                  cases[i].name,
                  cases[i].expected_root,
                  tree.root->value);

            destroy(&tree);
            return EXIT_FAILURE;
        }

        printf("  PASS  %-12s  root = %d\n",
               cases[i].name, tree.root->value);

        destroy(&tree);
    }

    // Validator tests using stack-allocated nodes.
    // Never pass these nodes to destroy() or delete().
    rb_tree_node root = {.color = RB_BLACK, .value = 10};
    rb_tree_node left = {.color = RB_RED, .value = 5, .parent = &root};
    rb_tree_node right = {.color = RB_RED, .value = 15, .parent = &root};

    root.left = &left;
    root.right = &right;

    rb_tree sample = {.root = &root, .size = 3};

    puts("\nValidator tests");

    const rb_tree missing_root = {.root = NULL, .size = 42};

    if (rb_tree_is_valid(NULL) ||
        rb_tree_is_valid(&missing_root) ||
        !rb_tree_is_valid(&sample)) {
        ERROR("Unexpected result for NULL tree, missing root or valid sample.");
        return EXIT_FAILURE;
    }

    puts("  PASS  NULL tree, missing root and valid sample");

    // Corrupt parent pointer.
    left.parent = &right;
    const int bad_parent = rb_tree_is_valid(&sample);
    left.parent = &root;

    // Corrupt black-height.
    left.color = RB_BLACK;
    const int uneven = rb_tree_is_valid(&sample);
    left.color = RB_RED;

    // Introduce duplicate value.
    right.value = 10;
    const int duplicate = rb_tree_is_valid(&sample);
    right.value = 15;

    // Introduce circular pointer.
    root.left = &root;
    const int cycle = rb_tree_is_valid(&sample);
    root.left = &left;

    if (bad_parent || uneven || duplicate || cycle ||
        !rb_tree_is_valid(&sample)) {
        ERROR("Expected all zeros. Parent=%d, black height=%d, duplicate=%d, cycle=%d.",
              bad_parent, uneven, duplicate, cycle);
        return EXIT_FAILURE;
    }

    puts("  PASS  Bad parent, unequal black heights, duplicate key and cycle rejected");

    // Single-node deletion test.
    if (!insert(&tree, 42) || tree.size != 1 || !rb_tree_is_valid(&tree)) {
        ERROR("Could not set up the single-node deletion test.");
        return EXIT_FAILURE;
    }

    delete(&tree, 42);

    if (tree.root != NULL || tree.size != 0 || !rb_tree_is_valid(&tree)) {
        ERROR("Deleting the only node should leave an empty tree.");
        return EXIT_FAILURE;
    }

    puts("\nPASS  Deleting the only node leaves an empty tree.");
    puts("All checks passed.");

    return EXIT_SUCCESS;
}

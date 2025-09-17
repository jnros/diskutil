#include "diskutil.h"

file_node_t* create_file_node(const char *name, const char *full_path, bool is_dir) {
    file_node_t *node = malloc(sizeof(file_node_t));
    if (!node) return NULL;

    node->name = strdup(name);
    node->full_path = strdup(full_path);
    node->extension = is_dir ? NULL : extract_extension(name);
    node->size = 0;
    node->file_count = 0;
    node->is_dir = is_dir;
    node->parent = NULL;
    node->children = NULL;
    node->child_count = 0;
    node->child_capacity = 0;
    node->expanded = false;

    if (is_dir) {
        node->children = malloc(INITIAL_CHILD_CAPACITY * sizeof(file_node_t*));
        if (node->children) {
            node->child_capacity = INITIAL_CHILD_CAPACITY;
        }
    }

    return node;
}

void free_file_node(file_node_t *node) {
    if (!node) return;

    // Recursively free children
    for (size_t i = 0; i < node->child_count; i++) {
        free_file_node(node->children[i]);
    }

    free(node->name);
    free(node->full_path);
    free(node->extension);
    free(node->children);
    free(node);
}

void add_child(file_node_t *parent, file_node_t *child) {
    if (!parent || !child || !parent->is_dir) return;

    // Expand children array if needed
    if (parent->child_count >= parent->child_capacity) {
        size_t new_capacity = parent->child_capacity * 2;
        file_node_t **new_children = realloc(parent->children,
                                            new_capacity * sizeof(file_node_t*));
        if (!new_children) return;

        parent->children = new_children;
        parent->child_capacity = new_capacity;
    }

    parent->children[parent->child_count++] = child;
    child->parent = parent;

    // Update file count
    if (!child->is_dir) {
        parent->file_count++;
    }
}

void sort_children_by_size(file_node_t *node) {
    if (!node || !node->is_dir || node->child_count <= 1) return;

    // Simple bubble sort (good enough for typical directory sizes)
    for (size_t i = 0; i < node->child_count - 1; i++) {
        for (size_t j = 0; j < node->child_count - i - 1; j++) {
            if (node->children[j]->size < node->children[j + 1]->size) {
                file_node_t *temp = node->children[j];
                node->children[j] = node->children[j + 1];
                node->children[j + 1] = temp;
            }
        }
    }
}

char* extract_extension(const char *filename) {
    if (!filename) return NULL;

    const char *dot = strrchr(filename, '.');
    if (!dot || dot == filename) return NULL;

    // Check if it's a hidden file (starts with dot)
    if (filename[0] == '.' && dot == filename) return NULL;

    return strdup(dot);
}

void propagate_size_up(file_node_t *node, uint64_t size_delta) {
    file_node_t *current = node;
    while (current) {
        current->size += size_delta;
        current = current->parent;
    }
}
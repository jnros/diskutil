#ifndef DISKUTIL_H
#define DISKUTIL_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ncurses.h>
#include <errno.h>
#include <stdatomic.h>

#define MAX_PATH 4096
#define MAX_THREADS 16
#define DEFAULT_THREADS 4
#define INITIAL_CHILD_CAPACITY 16
#define max(a,b) ((a) > (b) ? (a) : (b))
#define min(a,b) ((a) < (b) ? (a) : (b))

typedef struct file_node {
    char *name;
    char *full_path;
    char *extension;
    uint64_t size;
    uint32_t file_count;
    bool is_dir;
    struct file_node *parent;
    struct file_node **children;
    size_t child_count;
    size_t child_capacity;
    bool expanded;
} file_node_t;

typedef struct {
    char **paths;
    int path_count;
    int path_capacity;
    pthread_mutex_t mutex;
} work_queue_t;

typedef struct {
    pthread_t *threads;
    int thread_count;
    work_queue_t *queue;
    file_node_t *root;
    pthread_mutex_t tree_mutex;
    atomic_uint files_processed;
    atomic_uint dirs_processed;
    bool scanning_complete;
} scanner_context_t;

typedef struct {
    file_node_t *root;
    file_node_t *current_dir;
    int selected_index;
    int scroll_offset;
    int screen_height;
    int screen_width;
    bool show_treemap;
} ui_state_t;

// Core data structure functions
file_node_t* create_file_node(const char *name, const char *full_path, bool is_dir);
void free_file_node(file_node_t *node);
void add_child(file_node_t *parent, file_node_t *child);
void sort_children_by_size(file_node_t *node);
char* extract_extension(const char *filename);

// Scanner functions
scanner_context_t* create_scanner_context(int thread_count);
void free_scanner_context(scanner_context_t *ctx);
void scan_directory_parallel(const char *root_path, int thread_count, file_node_t **result);
void* scanner_thread(void *arg);
void propagate_size_up(file_node_t *node, uint64_t size_delta);

// Work queue functions
work_queue_t* create_work_queue(void);
void free_work_queue(work_queue_t *queue);
bool push_work(work_queue_t *queue, const char *path);
char* pop_work(work_queue_t *queue);

// UI functions
void init_ui(void);
void cleanup_ui(void);
void run_ui(file_node_t *root);
void draw_tree_view(ui_state_t *state);
void draw_treemap_view(ui_state_t *state);
void handle_input(ui_state_t *state, int ch);

// Utility functions
char* format_size(uint64_t bytes);
void print_progress(scanner_context_t *ctx);

#endif
#include "diskutil.h"

scanner_context_t* create_scanner_context(int thread_count) {
    scanner_context_t *ctx = malloc(sizeof(scanner_context_t));
    if (!ctx) return NULL;

    ctx->threads = malloc(thread_count * sizeof(pthread_t));
    if (!ctx->threads) {
        free(ctx);
        return NULL;
    }

    ctx->thread_count = thread_count;
    ctx->queue = create_work_queue();
    if (!ctx->queue) {
        free(ctx->threads);
        free(ctx);
        return NULL;
    }

    ctx->root = NULL;
    atomic_init(&ctx->files_processed, 0);
    atomic_init(&ctx->dirs_processed, 0);
    ctx->scanning_complete = false;

    if (pthread_mutex_init(&ctx->tree_mutex, NULL) != 0) {
        free_work_queue(ctx->queue);
        free(ctx->threads);
        free(ctx);
        return NULL;
    }

    return ctx;
}

void free_scanner_context(scanner_context_t *ctx) {
    if (!ctx) return;

    free_work_queue(ctx->queue);
    free(ctx->threads);
    pthread_mutex_destroy(&ctx->tree_mutex);
    free(ctx);
}

void* scanner_thread(void *arg) {
    scanner_context_t *ctx = (scanner_context_t*)arg;

    while (!ctx->scanning_complete) {
        char *dir_path = pop_work(ctx->queue);
        if (!dir_path) {
            usleep(1000); // 1ms sleep when no work
            continue;
        }

        DIR *dir = opendir(dir_path);
        if (!dir) {
            free(dir_path);
            continue;
        }

        // Find the corresponding node in the tree
        file_node_t *dir_node = NULL;
        pthread_mutex_lock(&ctx->tree_mutex);

        // Simple recursive search to find the node
        file_node_t* find_node_by_path(file_node_t *node, const char *path) {
            if (!node || !path) return NULL;
            if (strcmp(node->full_path, path) == 0) return node;

            for (size_t i = 0; i < node->child_count; i++) {
                file_node_t *found = find_node_by_path(node->children[i], path);
                if (found) return found;
            }
            return NULL;
        }

        dir_node = find_node_by_path(ctx->root, dir_path);
        pthread_mutex_unlock(&ctx->tree_mutex);

        struct dirent *entry;
        uint64_t total_size = 0;

        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            char full_path[MAX_PATH];
            snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);

            struct stat st;
            if (stat(full_path, &st) != 0) {
                continue;
            }

            pthread_mutex_lock(&ctx->tree_mutex);

            if (dir_node) {
                file_node_t *child = create_file_node(entry->d_name, full_path, S_ISDIR(st.st_mode));
                if (child) {
                    if (S_ISDIR(st.st_mode)) {
                        // Add directory to work queue
                        push_work(ctx->queue, full_path);
                        atomic_fetch_add(&ctx->dirs_processed, 1);
                    } else {
                        child->size = st.st_size;
                        total_size += st.st_size;
                        atomic_fetch_add(&ctx->files_processed, 1);
                    }
                    add_child(dir_node, child);
                }
            }

            pthread_mutex_unlock(&ctx->tree_mutex);
        }

        closedir(dir);

        // Update directory size
        if (dir_node) {
            pthread_mutex_lock(&ctx->tree_mutex);
            dir_node->size += total_size;
            pthread_mutex_unlock(&ctx->tree_mutex);
        }

        free(dir_path);
    }

    return NULL;
}

void scan_directory_parallel(const char *root_path, int thread_count, file_node_t **result) {
    scanner_context_t *ctx = create_scanner_context(thread_count);
    if (!ctx) {
        *result = NULL;
        return;
    }

    // Create root node
    ctx->root = create_file_node(root_path, root_path, true);
    if (!ctx->root) {
        free_scanner_context(ctx);
        *result = NULL;
        return;
    }

    // Add root directory to work queue
    push_work(ctx->queue, root_path);

    // Initialize progress display
    printf("\n");
    for (int i = 0; i < thread_count; i++) {
        printf("   Thread %d: [*] Starting...\n", i + 1);
    }
    printf("\n");

    // Start worker threads
    for (int i = 0; i < thread_count; i++) {
        if (pthread_create(&ctx->threads[i], NULL, scanner_thread, ctx) != 0) {
            // Handle thread creation failure
            ctx->thread_count = i; // Update count to reflect actual threads created
            break;
        }
    }

    // Monitor progress and detect completion
    int prev_work_count = 1;
    int stable_count = 0;
    int progress_frame = 0;

    while (stable_count < 10) { // Wait for work queue to be stable for a bit
        usleep(100000); // 100ms

        pthread_mutex_lock(&ctx->queue->mutex);
        int current_work_count = ctx->queue->path_count;
        pthread_mutex_unlock(&ctx->queue->mutex);

        if (current_work_count == 0 && prev_work_count == 0) {
            stable_count++;
        } else {
            stable_count = 0;
        }
        prev_work_count = current_work_count;

        // Move cursor up to overwrite thread status
        printf("\033[%dA", thread_count + 1);

        // Print thread status with cool progress bars
        for (int i = 0; i < thread_count; i++) {
            if (i < ctx->thread_count) {
                // Create a 20-character progress bar that moves left to right
                char progress_bar[21] = {0};
                int bar_pos = (progress_frame + i * 5) % 20; // Offset each thread

                // Fill with background
                for (int j = 0; j < 20; j++) {
                    progress_bar[j] = '-';
                }

                // Add moving highlight (3 chars wide)
                for (int j = 0; j < 3; j++) {
                    int pos = (bar_pos + j) % 20;
                    progress_bar[pos] = (j == 1) ? '#' : '=';  // Center brighter
                }

                printf("   Thread %d: [%s] Scanning...\033[K\n", i + 1, progress_bar);
            } else {
                printf("   Thread %d: [--------------------] Failed\033[K\n", i + 1);
            }
        }

        // Print overall progress
        printf("   Found: %u files, %u dirs | Queue: %d\033[K\n",
               atomic_load(&ctx->files_processed),
               atomic_load(&ctx->dirs_processed),
               current_work_count);

        fflush(stdout);
        progress_frame = (progress_frame + 1) % 20;
    }

    // Final status - threads completed
    printf("\033[%dA", thread_count + 1);
    for (int i = 0; i < thread_count; i++) {
        if (i < ctx->thread_count) {
            printf("   Thread %d: [####################] Complete!\033[K\n", i + 1);
        } else {
            printf("   Thread %d: [--------------------] Failed\033[K\n", i + 1);
        }
    }
    printf("   All threads completed!\033[K\n");
    fflush(stdout);

    // Signal completion and wait for threads
    ctx->scanning_complete = true;

    for (int i = 0; i < ctx->thread_count; i++) {
        pthread_join(ctx->threads[i], NULL);
    }

    printf("\nScanning complete!\n");

    // Calculate directory sizes by summing children (post-order traversal)
    uint64_t calculate_sizes_recursive(file_node_t *node) {
        if (!node) return 0;

        if (!node->is_dir) {
            // File - size already set
            return node->size;
        }

        // Directory - sum up all children
        uint64_t total = 0;
        for (size_t i = 0; i < node->child_count; i++) {
            total += calculate_sizes_recursive(node->children[i]);
        }
        node->size = total;
        return total;
    }

    calculate_sizes_recursive(ctx->root);

    // Sort all directories by size
    void sort_recursive(file_node_t *node) {
        if (!node || !node->is_dir) return;

        sort_children_by_size(node);
        for (size_t i = 0; i < node->child_count; i++) {
            sort_recursive(node->children[i]);
        }
    }

    sort_recursive(ctx->root);

    *result = ctx->root;
    ctx->root = NULL; // Don't free with context
    free_scanner_context(ctx);
}
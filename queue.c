#include "diskutil.h"

work_queue_t* create_work_queue(void) {
    work_queue_t *queue = malloc(sizeof(work_queue_t));
    if (!queue) return NULL;

    queue->paths = malloc(1000 * sizeof(char*));
    if (!queue->paths) {
        free(queue);
        return NULL;
    }

    queue->path_count = 0;
    queue->path_capacity = 1000;

    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        free(queue->paths);
        free(queue);
        return NULL;
    }

    return queue;
}

void free_work_queue(work_queue_t *queue) {
    if (!queue) return;

    pthread_mutex_lock(&queue->mutex);

    // Free remaining paths
    for (int i = 0; i < queue->path_count; i++) {
        free(queue->paths[i]);
    }

    free(queue->paths);
    pthread_mutex_unlock(&queue->mutex);
    pthread_mutex_destroy(&queue->mutex);
    free(queue);
}

bool push_work(work_queue_t *queue, const char *path) {
    if (!queue || !path) return false;

    pthread_mutex_lock(&queue->mutex);

    // Expand if needed
    if (queue->path_count >= queue->path_capacity) {
        int new_capacity = queue->path_capacity * 2;
        char **new_paths = realloc(queue->paths, new_capacity * sizeof(char*));
        if (!new_paths) {
            pthread_mutex_unlock(&queue->mutex);
            return false;
        }
        queue->paths = new_paths;
        queue->path_capacity = new_capacity;
    }

    queue->paths[queue->path_count++] = strdup(path);

    pthread_mutex_unlock(&queue->mutex);
    return true;
}

char* pop_work(work_queue_t *queue) {
    if (!queue) return NULL;

    pthread_mutex_lock(&queue->mutex);

    if (queue->path_count == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return NULL;
    }

    char *path = queue->paths[--queue->path_count];

    pthread_mutex_unlock(&queue->mutex);
    return path;
}
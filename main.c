#include "diskutil.h"

void print_usage(const char *program_name) {
    printf("Usage: %s [options] [directory]\n\n", program_name);
    printf("Options:\n");
    printf("  -t, --threads NUM    Number of scanner threads (default: 4)\n");
    printf("  -h, --help          Show this help message\n\n");
    printf("Controls:\n");
    printf("  Arrow keys or hjkl   Navigate\n");
    printf("  Enter or Space       Expand/collapse directory\n");
    printf("  v                    Toggle treemap view\n");
    printf("  /                    Search by extension\n");
    printf("  q                    Quit\n\n");
    printf("Examples:\n");
    printf("  %s                   Scan current directory\n", program_name);
    printf("  %s /home/user        Scan home directory\n", program_name);
    printf("  %s -t 8 /var/log     Scan with 8 threads\n", program_name);
}

char* format_size(uint64_t bytes) {
    static char buffer[32];
    const char *units[] = {"B", "K", "M", "G", "T"};
    int unit = 0;
    double size = bytes;

    while (size >= 1024.0 && unit < 4) {
        size /= 1024.0;
        unit++;
    }

    if (unit == 0) {
        snprintf(buffer, sizeof(buffer), "%lu%s", (unsigned long)size, units[unit]);
    } else {
        snprintf(buffer, sizeof(buffer), "%.1f%s", size, units[unit]);
    }

    return buffer;
}

void print_tree_simple(file_node_t *node, int depth) {
    if (!node) return;

    // Print indentation
    for (int i = 0; i < depth; i++) {
        printf("  ");
    }

    // Print node info
    printf("%s %s", node->is_dir ? "[DIR]" : "[FILE]", node->name);
    if (node->extension) {
        printf(" [%s]", node->extension);
    }
    printf(" (%s)\n", format_size(node->size));

    // Print children (limit depth for initial test)
    if (node->is_dir && depth < 2) {
        for (size_t i = 0; i < node->child_count; i++) {
            print_tree_simple(node->children[i], depth + 1);
        }
    }
}

int main(int argc, char *argv[]) {
    int thread_count = DEFAULT_THREADS;
    char *scan_path = ".";

    // Simple argument parsing
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--threads") == 0) {
            if (i + 1 < argc) {
                thread_count = atoi(argv[++i]);
                if (thread_count < 1 || thread_count > MAX_THREADS) {
                    fprintf(stderr, "Error: Thread count must be between 1 and %d\n", MAX_THREADS);
                    return 1;
                }
            } else {
                fprintf(stderr, "Error: --threads requires a number\n");
                return 1;
            }
        } else if (argv[i][0] != '-') {
            scan_path = argv[i];
        } else {
            fprintf(stderr, "Error: Unknown option %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    // Validate path
    struct stat st;
    if (stat(scan_path, &st) != 0) {
        fprintf(stderr, "Error: Cannot access path '%s': %s\n", scan_path, strerror(errno));
        return 1;
    }

    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Error: '%s' is not a directory\n", scan_path);
        return 1;
    }

    printf("DiskUtil - Read-Only Disk Usage Analyzer\n");
    printf("   → Safe: Only reads files, never modifies or deletes anything\n");
    printf("   → Scanning: '%s' with %d threads\n", scan_path, thread_count);

    file_node_t *result = NULL;
    scan_directory_parallel(scan_path, thread_count, &result);

    if (!result) {
        fprintf(stderr, "Error: Failed to scan directory\n");
        return 1;
    }

    printf("\nScan complete: %s in %u files\n", format_size(result->size), result->file_count);
    printf("Launching interactive browser (press 'q' to quit)...\n");
    printf("   Press Enter to continue...");
    fflush(stdout);
    getchar();

    // Initialize and run interactive UI
    init_ui();
    run_ui(result);
    cleanup_ui();

    printf("\nThanks for using DiskUtil!\n");

    free_file_node(result);
    return 0;
}
#include "diskutil.h"

void init_ui(void) {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    // Clear any buffered input
    flushinp();

    if (has_colors()) {
        start_color();
        use_default_colors();

        // Color pairs for different file extensions
        init_pair(1, COLOR_CYAN, -1);     // Directories
        init_pair(2, COLOR_GREEN, -1);    // Text files (.txt, .md, .log)
        init_pair(3, COLOR_YELLOW, -1);   // Code files (.c, .h, .py, .js)
        init_pair(4, COLOR_RED, -1);      // Executables/binaries
        init_pair(5, COLOR_MAGENTA, -1);  // Archives (.zip, .tar, .gz)
        init_pair(6, COLOR_BLUE, -1);     // Media (.mp4, .jpg, .png)
        init_pair(7, COLOR_WHITE, -1);    // Other files
    }
}

void cleanup_ui(void) {
    endwin();
}

static int get_color_for_extension(const char *extension) {
    if (!extension) return 7; // Default color

    // Executables and binaries
    if (strcmp(extension, ".exe") == 0 ||
        strcmp(extension, ".bin") == 0 ||
        strcmp(extension, ".out") == 0) return 4;

    // Archives
    if (strcmp(extension, ".zip") == 0 ||
        strcmp(extension, ".tar") == 0 ||
        strcmp(extension, ".gz") == 0 ||
        strcmp(extension, ".bz2") == 0 ||
        strcmp(extension, ".xz") == 0 ||
        strcmp(extension, ".iso") == 0) return 5;

    // Media files
    if (strcmp(extension, ".mp4") == 0 ||
        strcmp(extension, ".avi") == 0 ||
        strcmp(extension, ".mkv") == 0 ||
        strcmp(extension, ".jpg") == 0 ||
        strcmp(extension, ".jpeg") == 0 ||
        strcmp(extension, ".png") == 0 ||
        strcmp(extension, ".gif") == 0) return 6;

    // Code files
    if (strcmp(extension, ".c") == 0 ||
        strcmp(extension, ".h") == 0 ||
        strcmp(extension, ".cpp") == 0 ||
        strcmp(extension, ".py") == 0 ||
        strcmp(extension, ".js") == 0 ||
        strcmp(extension, ".html") == 0 ||
        strcmp(extension, ".css") == 0) return 3;

    // Text files
    if (strcmp(extension, ".txt") == 0 ||
        strcmp(extension, ".md") == 0 ||
        strcmp(extension, ".log") == 0 ||
        strcmp(extension, ".conf") == 0) return 2;

    return 7; // Default
}

static void draw_header(ui_state_t *state) {
    int width = getmaxx(stdscr);

    attron(A_REVERSE);
    mvprintw(0, 0, "%-*s", width, " DiskUtil - Navigate: hjkl/arrows | Enter: expand | v: treemap | q: quit");
    attroff(A_REVERSE);

    mvprintw(1, 0, "Current: %s", state->current_dir->full_path);
    mvprintw(2, 0, "Total: %s", format_size(state->root->size));
}

static void draw_file_line(int y, int x, file_node_t *node, bool selected, bool expanded) {
    int color = node->is_dir ? 1 : get_color_for_extension(node->extension);

    if (selected) {
        attron(A_REVERSE);
    }

    attron(COLOR_PAIR(color));

    char icon = node->is_dir ? (expanded ? '-' : '+') : ' ';
    char size_str[16];
    strcpy(size_str, format_size(node->size));

    mvprintw(y, x, "%c %s %s",
             icon,
             node->name,
             size_str);

    attroff(COLOR_PAIR(color));

    if (selected) {
        attroff(A_REVERSE);
    }
}

void draw_tree_view(ui_state_t *state) {
    clear();

    draw_header(state);

    int start_y = 4;
    int max_lines = LINES - start_y - 1;
    int line = 0;

    // Show parent directory option if not at root
    if (state->current_dir->parent) {
        bool selected = (state->selected_index == 0);
        if (selected) attron(A_REVERSE);
        mvprintw(start_y + line, 2, ".. (parent directory)");
        if (selected) attroff(A_REVERSE);
        line++;
    }

    // Calculate scroll offset
    int parent_offset = state->current_dir->parent ? 1 : 0;
    int start_item = state->scroll_offset;
    int visible_items = 0;

    for (size_t i = start_item; i < state->current_dir->child_count && visible_items < max_lines - parent_offset; i++) {
        file_node_t *child = state->current_dir->children[i];
        bool selected = (state->selected_index == (int)(i + parent_offset));

        draw_file_line(start_y + line, 2, child, selected, child->expanded);

        line++;
        visible_items++;

        // If this directory is expanded, show its children
        if (child->is_dir && child->expanded) {
            for (size_t j = 0; j < child->child_count && line < max_lines; j++) {
                file_node_t *grandchild = child->children[j];

                draw_file_line(start_y + line, 6, grandchild, false, false);
                line++;
            }
        }
    }

    // Status line
    mvprintw(LINES - 1, 0, "Items: %lu | Selected: %d/%d",
             state->current_dir->child_count + parent_offset,
             state->selected_index + 1,
             (int)(state->current_dir->child_count + parent_offset));

    refresh();
}

void handle_input(ui_state_t *state, int ch) {
    int parent_offset = state->current_dir->parent ? 1 : 0;
    int max_index = state->current_dir->child_count + parent_offset - 1;

    switch (ch) {
        case 'q':
        case 'Q':
            // Quit will be handled by main loop
            break;

        case KEY_UP:
        case 'k':
            if (state->selected_index > 0) {
                state->selected_index--;
                // Adjust scroll if needed
                if (state->selected_index < state->scroll_offset + parent_offset) {
                    state->scroll_offset = max(0, state->selected_index - parent_offset);
                }
            }
            break;

        case KEY_DOWN:
        case 'j':
            if (state->selected_index < max_index) {
                state->selected_index++;
                // Adjust scroll if needed
                int visible_lines = LINES - 5; // Header + status
                if (state->selected_index >= state->scroll_offset + visible_lines) {
                    state->scroll_offset = state->selected_index - visible_lines + 1;
                }
            }
            break;

        case KEY_ENTER:
        case '\r':
        case '\n':
        case ' ':
            // Navigate or expand
            if (state->selected_index == 0 && state->current_dir->parent) {
                // Go to parent directory
                state->current_dir = state->current_dir->parent;
                state->selected_index = 0;
                state->scroll_offset = 0;
            } else {
                int child_index = state->selected_index - parent_offset;
                if (child_index >= 0 && child_index < (int)state->current_dir->child_count) {
                    file_node_t *selected = state->current_dir->children[child_index];
                    if (selected->is_dir) {
                        if (selected->child_count > 0) {
                            // Navigate into directory
                            state->current_dir = selected;
                            state->selected_index = 0;
                            state->scroll_offset = 0;
                        } else {
                            // Toggle expansion for empty directories
                            selected->expanded = !selected->expanded;
                        }
                    }
                }
            }
            break;

        case 'v':
        case 'V':
            // Toggle treemap view
            state->show_treemap = !state->show_treemap;
            break;

        case 'h':
        case KEY_LEFT:
            // Go to parent directory
            if (state->current_dir->parent) {
                state->current_dir = state->current_dir->parent;
                state->selected_index = 0;
                state->scroll_offset = 0;
            }
            break;

        case 'l':
        case KEY_RIGHT:
            // Enter selected directory
            if (state->selected_index >= parent_offset) {
                int child_index = state->selected_index - parent_offset;
                if (child_index < (int)state->current_dir->child_count) {
                    file_node_t *selected = state->current_dir->children[child_index];
                    if (selected->is_dir && selected->child_count > 0) {
                        state->current_dir = selected;
                        state->selected_index = 0;
                        state->scroll_offset = 0;
                    }
                }
            }
            break;
    }
}

void draw_treemap_view(ui_state_t *state) {
    clear();

    draw_header(state);

    int start_y = 4;
    int width = COLS - 4;

    mvprintw(start_y, 2, "ASCII Treemap View (Work in Progress)");
    mvprintw(start_y + 2, 2, "Current directory: %s", state->current_dir->name);
    mvprintw(start_y + 3, 2, "Total size: %s", format_size(state->current_dir->size));

    // Simple bar chart representation for now
    if (state->current_dir->child_count > 0) {
        mvprintw(start_y + 5, 2, "Files by size:");

        uint64_t max_size = 0;
        for (size_t i = 0; i < state->current_dir->child_count; i++) {
            if (state->current_dir->children[i]->size > max_size) {
                max_size = state->current_dir->children[i]->size;
            }
        }

        int line = start_y + 6;
        for (size_t i = 0; i < state->current_dir->child_count && line < LINES - 2; i++) {
            file_node_t *child = state->current_dir->children[i];

            int bar_width = max_size > 0 ? (child->size * (width - 30)) / max_size : 0;
            if (bar_width < 1 && child->size > 0) bar_width = 1;

            int color = child->is_dir ? 1 : get_color_for_extension(child->extension);

            mvprintw(line, 2, "%-20s", child->name);
            mvprintw(line, 23, "%10s ", format_size(child->size));

            attron(COLOR_PAIR(color));
            for (int j = 0; j < bar_width; j++) {
                mvaddch(line, 35 + j, '=');
            }
            attroff(COLOR_PAIR(color));

            line++;
        }
    }

    mvprintw(LINES - 1, 0, "Press 'v' to return to tree view | 'q' to quit");
    refresh();
}

void run_ui(file_node_t *root) {
    ui_state_t state = {
        .root = root,
        .current_dir = root,
        .selected_index = 0,
        .scroll_offset = 0,
        .screen_height = LINES,
        .screen_width = COLS,
        .show_treemap = false
    };

    // Show initial help screen
    clear();
    mvprintw(LINES/2 - 2, (COLS - 40)/2, "DiskUtil Interactive Browser");
    mvprintw(LINES/2 - 1, (COLS - 40)/2, "Navigation: hjkl or arrow keys");
    mvprintw(LINES/2, (COLS - 40)/2, "Enter: dive into directories");
    mvprintw(LINES/2 + 1, (COLS - 40)/2, "v: toggle treemap view, q: quit");
    mvprintw(LINES/2 + 3, (COLS - 40)/2, "Press any key to start browsing...");
    refresh();
    getch(); // Wait for any key

    int ch;

    while ((ch = getch()) != 'q' && ch != 'Q') {
        handle_input(&state, ch);

        if (state.show_treemap) {
            draw_treemap_view(&state);
        } else {
            draw_tree_view(&state);
        }
    }
}
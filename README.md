# DiskUtil

Multithreaded disk usage analyzer for Linux cmd line with interactive ncurses browser.

## What it does

Scans directories in parallel using configurable thread count, builds a tree of files/directories, and provides an interactive TUI for browsing disk usage. Think `du` meets `ncdu` but written from scratch to understand threading and TUI programming.

## Technical details

- Multithreaded directory scanning with work queue
- Thread synchronization using mutexes and atomics
- ncurses-based interactive UI with vim-style navigation
- Proper C program structure (6 modules)
- Built with assistance from Claude Code (wanted to learn the tool while building something useful)

## Build & Run
```bash
make
./diskutil /path/to/scan
```

## Why I built this 
Explore multithreaded C programming, work queues, and ncurses TUI development. Also my first project using Claude Code as a development tool.

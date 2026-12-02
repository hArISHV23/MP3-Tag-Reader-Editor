cat > README.md << 'EOF'
# MP3 Tag Reader and Editor in C

A command-line application developed in C to read and edit ID3v2.3 metadata in MP3 files.

## Features

- Read MP3 metadata
- Edit title
- Edit artist
- Edit album
- Edit year
- Edit genre
- Edit comments
- Handle metadata using file operations
- Support large frame payloads

## Technologies Used

- C Programming
- File Handling
- Pointers and Dynamic Memory Allocation
- Structures and Enumerations
- Bitwise Operations
- Makefile
- GCC
- Linux

## Project Structure

- `main.c` – Command-line argument handling
- `view.c`, `view.h` – Reading MP3 metadata
- `edit.c`, `edit.h` – Editing MP3 metadata
- `types.h` – Shared definitions
- `Makefile` – Build automation

## Compilation

```bash
make

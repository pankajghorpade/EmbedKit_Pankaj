
# EmbedKit_Pankaj

**Developer:** Pankaj Ghorpade

## Project Description

Embed Kit is an Embedded C utility library assignment developed using standard C99.

### Module 1: UART Frame Parser

Implemented a byte-by-byte UART frame parser using a finite state machine.

Features:
- Start-of-frame detection (0xAA).
- Command and payload length extraction.
- Payload reception (0–16 bytes).
- XOR checksum validation.
- Configurable inter-byte timeout.
- Automatic parser reset and recovery.
- Timestamp-based byte feeding and logging.

## Requirements

- C99 compatible compiler
- GCC
- Standard C libraries only

## Build Instructions

Compile using:

```bash
gcc -Wall -std=c99 uart_parser/uart_parser.c -o uart_parser
```

Run on Linux:

```bash
./uart_parser
```

Run on Windows:

```bash
uart_parser.exe
```

## Test Cases

1. Clean valid UART frame.
2. Inter-byte timeout and recovery.
3. Two consecutive valid frames.
4. Timeout disabled.

## Project Structure

```text
EmbedKit_Pankaj/
├── README.md
└── uart_parser/
    └── uart_parser.c
```

# Financial Tick Data Processing Pipeline

A high-performance, multi-process, multi-threaded financial data processing system that reads stock tick CSV files and produces comprehensive VWAP/High/Low/Volume reports per symbol. Built with C++11 and POSIX IPC mechanisms for optimal performance.

## Overview

This project demonstrates advanced operating systems concepts through a real-world financial data processing pipeline. The system processes large volumes of stock tick data efficiently using multiple processes, threads, shared memory, semaphores, and other IPC mechanisms to calculate Volume-Weighted Average Price (VWAP), high/low prices, and trading volumes for each stock symbol.

## Features

### 🚀 **High Performance Architecture**
- **Multi-process Design**: Separate processes for ingestion, processing, and reporting
- **Multi-threading**: Concurrent data processing within processes
- **Shared Memory IPC**: Zero-copy data transfer between processes
- **Semaphore Synchronization**: Coordinated access to shared resources

### 📊 **Financial Data Processing**
- **VWAP Calculation**: Volume-Weighted Average Price per symbol
- **High/Low Tracking**: Maximum and minimum prices per symbol
- **Volume Aggregation**: Total trading volume per symbol
- **Real-time Processing**: Stream processing of tick data

### 🔧 **System Integration**
- **CSV Parser**: Efficient parsing of financial tick data
- **Named Pipes**: Inter-process communication channels
- **Signal Handling**: Graceful shutdown and error recovery
- **Resource Management**: Automatic cleanup of system resources

## Technology Stack

### Core Technologies
- **C++11**: Modern C++ features for efficient development
- **POSIX Threads**: Multi-threading support (`-lpthread`)
- **Real-time Extensions**: System timing and synchronization (`-lrt`)
- **Linux/Unix**: POSIX-compliant operating system

### IPC Mechanisms
- **Shared Memory**: High-speed data sharing between processes
- **Named Pipes (FIFO)**: Reliable message passing
- **Semaphores**: Process synchronization and resource locking
- **Signals**: Inter-process communication for control

## Project Structure

```
financial-tick-processor/
├── README.md                    # This documentation
├── Makefile                     # Build configuration
├── run.sh                       # Execution script
├── src/                         # Source code directory
│   ├── common/
│   │   └── common.h            # Shared definitions and data structures
│   ├── dispatcher.cpp          # Main process controller
│   ├── ingester.cpp            # Data ingestion process
│   ├── processor.cpp           # Data processing engine
│   └── reporter.cpp            # Report generation process
├── data/                       # Input data directory
│   └── sample.csv              # Sample tick data file
├── logs/                       # Runtime logs (created automatically)
└── report/                     # Output reports (created automatically)
```

## Installation & Setup

### Prerequisites

- **Linux Operating System** (WSL on Windows works)
- **GCC Compiler** with C++11 support
- **POSIX Threads Library** (`-lpthread`)
- **Real-time Library** (`-lrt`)

### Quick Setup

1. **Clone or Download** the project files
2. **Navigate to Project Directory**:
   ```bash
   cd financial-tick-processor
   ```

3. **Build the Project**:
   ```bash
   make clean
   make all
   ```

4. **Run the System**:
   ```bash
   ./run.sh
   ```

## Usage Guide

### Running the System

1. **Prepare Input Data**:
   - Place CSV files in the `data/` directory
   - Use the provided `sample.csv` as a format reference

2. **Execute the Pipeline**:
   ```bash
   ./run.sh
   ```

3. **Monitor Progress**:
   - Watch console output for real-time status
   - Check `logs/` directory for detailed logs
   - Find final reports in `report/` directory

### Input Data Format

CSV files should follow this format:
```csv
SYMBOL,TIMESTAMP,PRICE,VOLUME
AAPL,2024-01-01 09:30:00,150.25,1000
GOOGL,2024-01-01 09:30:01,2800.50,500
```

### Output Reports

The system generates reports in the `report/` directory with:
- **VWAP**: Volume-Weighted Average Price per symbol
- **High**: Maximum price observed per symbol
- **Low**: Minimum price observed per symbol
- **Volume**: Total trading volume per symbol

## Code Organization

### Core Components

#### `dispatcher.cpp`
- Main process controller and system orchestrator
- Manages child process lifecycle
- Handles system signals and graceful shutdown
- Coordinates IPC resource setup and cleanup

#### `ingester.cpp`
- Reads and parses CSV input files
- Chunks data for efficient processing
- Manages file I/O and data validation
- Feeds data to processing pipeline

#### `processor.cpp`
- Core financial calculations engine
- Computes VWAP, high/low prices, volumes
- Multi-threaded data processing
- Aggregates results per symbol

#### `reporter.cpp`
- Generates final output reports
- Formats and writes results to files
- Handles report generation timing
- Provides summary statistics

#### `common/common.h`
- Shared data structures and constants
- IPC resource definitions
- System configuration parameters
- Cross-process communication protocols

## Troubleshooting

### Common Issues

1. **Permission Errors**:
   ```bash
   # Ensure proper permissions for shared resources
   sudo chmod 666 /tmp/os_fifo
   ```

2. **Resource Cleanup**:
   ```bash
   # Manual cleanup if system crashes
   rm -f /tmp/os_fifo
   ipcrm -M /os_shm
   ipcrm -S /os_sem
   ```

3. **Build Errors**:
   ```bash
   # Check for required libraries
   sudo apt-get install build-essential
   ```

## License

This project is provided for educational purposes. Feel free to modify and distribute while maintaining proper attribution to the original author.

---

**Author: M.Sameer Saadi**

```bash
make
```

```bash
make clean
```

## Run

```bash
chmod +x run.sh
./run.sh
```

With custom options:

```bash
./run.sh -i data -o report -n 4 -q 10
```

| Flag | Description | Default |
|------|-------------|---------|
| `-i` | Input directory (CSV files) | `data` |
| `-o` | Output directory | `report` |
| `-n` | Number of worker threads | `4` |
| `-q` | Bounded queue size | `10` |
| `-c` | Clean logs and exit | — |
| `-h` | Show usage | — |

## Input Format

No header. One tick per line:

```
AAPL,150.0,100
TSLA,910.0,150
```

## Output

Terminal prints `report/report.txt` on completion. All process logs go to `logs/`.

```
report/report.txt   — formatted report
report/report.csv   — machine readable
logs/dispatcher.log
logs/ingester.log
logs/processor.log
logs/reporter.log
```

## Exit Codes

| Code | Meaning |
|------|---------|
| 0 | Success |
| 10 | Bad arguments |
| 20 | Resource creation failed |
| 30 | Child process died |
| 40 | I/O error |
| 130 | Killed by SIGINT |
| 143 | Killed by SIGTERM |
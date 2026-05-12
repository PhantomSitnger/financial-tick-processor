/**
 * common.h - Common Definitions for Financial Tick Data Processor
 * 
 * This header contains shared constants, data structures, and system resource
 * definitions used across all components of the financial tick data processing pipeline.
 * 
 * Author: M.Sameer Saadi
 * Description: OS-level financial data processing with IPC mechanisms
 */

#ifndef COMMON_H
#define COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

// System headers for IPC and synchronization
#include <semaphore.h>
#include <unistd.h>

#ifdef __cplusplus
}
#endif

// ===============================================
// SYSTEM CONFIGURATION CONSTANTS
// ===============================================

#define CHUNK_DATA_SIZE 4096    // Size of each data chunk in bytes
#define MAX_SYMBOLS 100         // Maximum number of stock symbols supported
#define MAX_LINE_LENGTH 256     // Maximum length of a CSV line
#define SHM_SIZE 4096           // Size of shared memory segment

// ===============================================
// INTER-PROCESS COMMUNICATION RESOURCES
// ===============================================

#define FIFO_PATH "/tmp/os_fifo"     // Path for named pipe (FIFO)
#define SHM_NAME "/os_shm"           // Name for shared memory segment
#define SEM_NAME "/os_sem"           // Name for semaphore

// ===============================================
// DATA STRUCTURES
// ===============================================

/**
 * struct Chunk - Data chunk structure for inter-process communication
 * 
 * This structure represents a chunk of CSV data that is passed between
 * processes through shared memory and synchronized with semaphores.
 */
struct Chunk
{
    int chunk_id;              // Unique identifier for this chunk
    int byte_count;            // Number of valid bytes in data field
    int source_file_id;        // ID of the source file this chunk came from
    bool is_eof;               // Flag indicating end-of-file reached
    char data[CHUNK_DATA_SIZE]; // Actual CSV data payload
};

struct TickData
{
    char symbol[16]; // stock symbol
    double total_price_volume;
    double total_volume;
    double high; // sab se zyada price
    double low; // sab se kam price
};

struct SharedMemory
{
    int num_records;
    struct TickData records[MAX_SYMBOLS];
};

enum ExitCodes
{
    EXIT_SUCCESS_CODE = 0,
    EXIT_BAD_ARGS = 10,
    EXIT_RESOURCE_CREATE_FAIL = 20,
    EXIT_CHILD_DIED = 30,
    EXIT_IO_ERROR = 40,
    EXIT_SIGINT = 130,
    EXIT_SIGTERM = 143
};

#endif

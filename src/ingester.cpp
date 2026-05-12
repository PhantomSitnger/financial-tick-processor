#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include "common/common.h"

using namespace std;

int fifofd = -1;
int filesdone = 0;
int chunksdone = 0;
int bytesdone = 0;
volatile sig_atomic_t stopnow = 0;

void signalhandler(int sig)
{
    if (sig == SIGUSR1)
    {
        cerr << "[ingester] PID:" << getpid() << " - Stats: Files: " << filesdone << ", Chunks: " << chunksdone << ", Bytes: " << bytesdone << endl;
    }
    else if (sig == SIGTERM)
    {
        cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - SIGTERM received, initiating shutdown" << endl;
        stopnow = 1;
    }
}

void setupsignalhandlers(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signalhandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
}

void sendeofchunk(void)
{
    Chunk eofchunk;
    memset(&eofchunk, 0, sizeof(eofchunk));
    eofchunk.is_eof = true;
    eofchunk.chunk_id = -1;
    if (fifofd >= 0)
    {
        write(fifofd, &eofchunk, sizeof(eofchunk));
        cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Sent EOF chunk to processor" << endl;
        close(fifofd);
        fifofd = -1;
    }
}

int processfile(const char* filepath, int fileid)
{
    ifstream inputfile(filepath);
    if (!inputfile.is_open())
    {
        cerr << "[ingester] PID:" << getpid() << " - Failed to open: " << filepath << endl;
        return -1;
    }
    string line;
    Chunk chunk;
    memset(&chunk, 0, sizeof(chunk));
    chunk.source_file_id = fileid;
    chunk.is_eof = false;
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Processing file" << endl;
    cout << "[ingester] PID:" << getpid() << " - File: " << filepath << endl;
    while (getline(inputfile, line))
    {
        if (stopnow)
        {
            inputfile.close();
            return -1;
        }
        line += '\n';
        int linelen = line.length();
        if (chunk.byte_count + linelen + 1 >= CHUNK_DATA_SIZE)
        {
            chunk.chunk_id = ++chunksdone;
            bytesdone += chunk.byte_count;
            if (write(fifofd, &chunk, sizeof(chunk)) != sizeof(chunk))
            {
                perror("write to FIFO failed");
                inputfile.close();
                return -1;
            }
            memset(&chunk, 0, sizeof(chunk));
            chunk.source_file_id = fileid;
            chunk.is_eof = false;
            cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Sent chunk" << endl;
            cout << "[ingester] PID:" << getpid() << " - Sent chunk " << chunksdone << " (" << bytesdone << " bytes)" << endl;
        }
        strncat(chunk.data, line.c_str(), CHUNK_DATA_SIZE - chunk.byte_count - 1);
        chunk.byte_count += linelen;
    }
    if (chunk.byte_count > 0)
    {
        chunk.chunk_id = ++chunksdone;
        bytesdone += chunk.byte_count;
        if (write(fifofd, &chunk, sizeof(chunk)) != sizeof(chunk))
        {
            perror("write to FIFO failed");
            inputfile.close();
            return -1;
        }
        cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Sent final chunk for file" << endl;
        cout << "[ingester] PID:" << getpid() << " - Sent final chunk " << chunksdone << " (" << bytesdone << " bytes)" << endl;
    }
    inputfile.close();
    return 0;
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        cerr << "Usage: " << argv[0] << " <input_dir>" << endl;
        return EXIT_BAD_ARGS;
    }
    setupsignalhandlers();
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Ingester starting" << endl;
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Opening FIFO for writing (will block until processor connects)" << endl;
    fifofd = open(FIFO_PATH, O_WRONLY);
    if (fifofd < 0)
    {
        perror("Failed to open FIFO");
        return EXIT_IO_ERROR;
    }
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - FIFO opened successfully" << endl;
    DIR* dir = opendir(argv[1]);
    if (!dir)
    {
        perror("Failed to open input directory");
        close(fifofd);
        return EXIT_IO_ERROR;
    }
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL)
    {
        if (strstr(entry->d_name, ".csv") == NULL)
        {
            continue;
        }
        if (stopnow)
        {
            break;
        }
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s/%s", argv[1], entry->d_name);
        filesdone++;
        if (processfile(filepath, filesdone) < 0)
        {
            closedir(dir);
            sendeofchunk();
            return EXIT_IO_ERROR;
        }
    }
    closedir(dir);
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - All files processed, sending EOF" << endl;
    sendeofchunk();
    cout << "[ingester] PID:" << getpid() << " PPID:" << getppid() << " - Ingester exiting cleanly" << endl;
    if (stopnow)
    {
        return EXIT_SIGTERM;
    }
    else
    {
        return EXIT_SUCCESS_CODE;
    }
}

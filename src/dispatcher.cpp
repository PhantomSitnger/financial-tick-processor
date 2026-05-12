/**
 * dispatcher.cpp - Main Process Controller for Financial Tick Data Processor
 * 
 * This is the main controller process that orchestrates the entire financial data
 * processing pipeline. It manages child processes, handles signals, and coordinates
 * inter-process communication resources.
 * 
 * Author: M.Sameer Saadi
 * Description: Multi-process financial data processing dispatcher
 */

#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <signal.h>
#include <ctime>
#include <sys/stat.h>
#include <errno.h>
#include "common/common.h"

using namespace std;

// ===============================================
// GLOBAL VARIABLES
// ===============================================

pid_t childpids[3];                              // Process IDs of child processes
time_t starttime[3];                             // Start times for each child process
volatile sig_atomic_t shouldshutdown = 0;       // Flag for graceful shutdown
volatile sig_atomic_t exitedchildren = 0;       // Counter for exited child processes
volatile sig_atomic_t isreportready = 0;        // Flag indicating report generation complete
const int totalchildren = 3;                     // Total number of child processes

// ===============================================
// RESOURCE CLEANUP FUNCTIONS
// ===============================================

/**
 * cleanupresources - Cleans up all IPC resources
 * 
 * Removes the named pipe, shared memory segment, and semaphore
 * to prevent resource leaks when the system shuts down.
 */
void cleanupresources(void)
{
    unlink(FIFO_PATH);      // Remove named pipe
    shm_unlink(SHM_NAME);    // Remove shared memory segment
    sem_unlink(SEM_NAME);    // Remove semaphore
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() 
         << " - Cleanup: FIFO, shared memory, and semaphore removed" << endl;
}

void signalhandler(int sig)
{
    if (sig == SIGINT || sig == SIGTERM)
    {
        cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Shutdown signal received, forwarding to children..." << endl;
        shouldshutdown = 1;
        for (int i = 0; i < totalchildren; i++)
        {
            if (childpids[i] > 0)
            {
                kill(childpids[i], SIGTERM);
            }
        }
    }
    else if (sig == SIGCHLD)
    {
        pid_t pid;
        int status;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
        {
            exitedchildren++;
            for (int i = 0; i < totalchildren; i++)
            {
                if (childpids[i] == pid)
                {
                    int exitcode;
                    if (WIFEXITED(status))
                    {
                        exitcode = WEXITSTATUS(status);
                    }
                    else if (WIFSIGNALED(status))
                    {
                        exitcode = 128 + WTERMSIG(status);
                    }
                    else
                    {
                        exitcode = 30;
                    }
                    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Child process exited" << endl;
                    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Summary: Child " << pid << " terminated | Exit Status: " << exitcode << " | Runtime: " << difftime(time(NULL), starttime[i]) << " seconds" << endl;
                    childpids[i] = -1;
                    break;
                }
            }
        }
    }
    else if (sig == SIGUSR1)
    {
        isreportready = 1;
        cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - SIGUSR1 received: Report is ready!" << endl;
    }
}

void setupsignalhandlers(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signalhandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGCHLD, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
}

pid_t spawnchild(const char* prog, char* argv[], int childidx)
{
    pid_t pid = fork(); // yeh fork karta hai - child process banata hai
    if (pid < 0)
    {
        perror("fork failed");
        return -1;
    }
    if (pid == 0)
    {
        char logpath[64];
        snprintf(logpath, sizeof(logpath), "logs/%s.log", prog + 2);
        int logfd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (logfd < 0)
        {
            perror("Failed to open log file");
            exit(EXIT_IO_ERROR);
        }
        if (dup2(logfd, STDOUT_FILENO) < 0 || dup2(logfd, STDERR_FILENO) < 0)
        {
            perror("dup2 failed");
            exit(EXIT_RESOURCE_CREATE_FAIL);
        }
        close(logfd);
        char* args[] = {(char*)prog, argv[1], argv[2], argv[3], argv[4], NULL};
        execvp(prog, args); // child mein naya program run karo
        perror("execvp failed");
        exit(EXIT_CHILD_DIED);
    }
    childpids[childidx] = pid; // parent mein child pid save karo
    starttime[childidx] = time(NULL);
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Spawned child process" << endl;
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Started " << prog << " (PID: " << pid << ")" << endl;
    return pid;
}

int main(int argc, char* argv[])
{
    if (argc < 5)
    {
        cerr << "Usage: " << argv[0] << " <input_dir> <output_dir> <num_threads> <queue_size>" << endl;
        return EXIT_BAD_ARGS;
    }
    mkdir("logs", 0755);
    int displog = open("logs/dispatcher.log", O_WRONLY | O_CREAT | O_TRUNC, 0666); // dispatcher apna log file mein redirect karo
    if (displog >= 0)
    {
        dup2(displog, STDOUT_FILENO);
        dup2(displog, STDERR_FILENO);
        close(displog);
    }
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Starting CSV Processing Pipeline - Financial Tick Data" << endl;
    cleanupresources();
    setupsignalhandlers();
    if (mkfifo(FIFO_PATH, 0666) == -1)
    {
        if (errno != EEXIST)
        {
            perror("mkfifo failed");
            return EXIT_RESOURCE_CREATE_FAIL;
        }
    }
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - FIFO created successfully" << endl;
    int shmfd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666); // shared memory create karo
    if (shmfd == -1)
    {
        perror("shm_open failed");
        cleanupresources();
        return EXIT_RESOURCE_CREATE_FAIL;
    }
    if (ftruncate(shmfd, sizeof(SharedMemory)) == -1)
    {
        perror("ftruncate failed");
        cleanupresources();
        return EXIT_RESOURCE_CREATE_FAIL;
    }
    close(shmfd);
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Shared memory segment created" << endl;
    sem_t* sem = sem_open(SEM_NAME, O_CREAT, 0666, 0); // semaphore create karo
    if (sem == SEM_FAILED)
    {
        perror("sem_open failed");
        cleanupresources();
        return EXIT_RESOURCE_CREATE_FAIL;
    }
    sem_close(sem);
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Named semaphore created" << endl;
    const char* programs[] = {"./ingester", "./processor", "./reporter"};
    for (int i = 0; i < totalchildren; i++)
    {
        if (spawnchild(programs[i], argv, i) < 0)
        {
            cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Failed to spawn child, initiating cleanup" << endl;
            for (int j = 0; j < i; j++)
            {
                if (childpids[j] > 0) kill(childpids[j], SIGTERM);
            }
            cleanupresources();
            return EXIT_CHILD_DIED;
        }
    }
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - All children spawned, entering sigsuspend loop" << endl;
    
    // cout << "===> YOU HAVE 5 SECONDS TO PRESS CTRL+C NOW <===" << endl;
    // sleep(5);
    
    
    sigset_t mask, oldmask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGCHLD);
    sigaddset(&mask, SIGUSR1);
    sigprocmask(SIG_BLOCK, &mask, &oldmask);
    while (exitedchildren < totalchildren && !shouldshutdown)
    {
        sigsuspend(&oldmask);
    }
    sigprocmask(SIG_UNBLOCK, &mask, NULL);
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Children have exited or shutdown requested" << endl;
    for (int i = 0; i < totalchildren; i++)
    {
        if (childpids[i] > 0)
        {
            int status;
            pid_t pid = waitpid(childpids[i], &status, 0);
            if (pid > 0)
            {
                int exitcode;
                if (WIFEXITED(status))
                {
                    exitcode = WEXITSTATUS(status);
                }
                else if (WIFSIGNALED(status))
                {
                    exitcode = 128 + WTERMSIG(status);
                }
                else
                {
                    exitcode = 30;
                }
                cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Final Summary: PID: " << pid << " | Exit Status: " << exitcode << " | Runtime: " << difftime(time(NULL), starttime[i]) << " seconds" << endl;
            }
        }
    }
    cleanupresources();
    int finalexitcode;
    if (shouldshutdown)
    {
        if (isreportready)
        {
            finalexitcode = EXIT_SUCCESS_CODE;
        }
        else
        {
            finalexitcode = EXIT_SIGTERM;
        }
    }
    else
    {
        finalexitcode = EXIT_SUCCESS_CODE;
    }
    cout << "[dispatcher] PID:" << getpid() << " PPID:" << getppid() << " - Exiting" << endl;
    return finalexitcode;
}

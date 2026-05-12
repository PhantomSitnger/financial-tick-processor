#include <iostream>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sstream>
#include <unordered_map>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <signal.h>
#include "common/common.h"

using namespace std;

#define MAXQUEUESIZE 100 // max queue size

struct Queue
{
    Chunk items[MAXQUEUESIZE];
    int head;
    int tail;
    int count;
};

Queue workqueue;
pthread_mutex_t queuemutex = PTHREAD_MUTEX_INITIALIZER;
sem_t semempty;
sem_t semfull;

unordered_map<string, TickData> aggtab;
pthread_mutex_t aggmutex = PTHREAD_MUTEX_INITIALIZER;

int threadcount = 0;
int maxqueue = 0;
int fifofd = -1;
volatile sig_atomic_t shouldstop = 0;

void logmessage(const string& msg)
{
    cout << "[processor] PID:" << getpid() << " PPID:" << getppid() << " - " << msg << endl;
}

void signalhandler(int sig)
{
    if (sig == SIGTERM)
    {
        logmessage("SIGTERM received, initiating shutdown");
        shouldstop = 1;
    }
    else if (sig == SIGUSR1)
    {
        cerr << "[processor] PID:" << getpid() << " - Stats: Aggregation table has " << aggtab.size() << " symbols" << endl;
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

void queueinit(void)
{
    workqueue.head = 0;
    workqueue.tail = 0;
    workqueue.count = 0;
}

int enqueue(Chunk* c)
{
    sem_wait(&semempty); // wait for empty slot
    pthread_mutex_lock(&queuemutex);
    workqueue.items[workqueue.tail] = *c;
    workqueue.tail = (workqueue.tail + 1) % maxqueue;
    workqueue.count++;
    pthread_mutex_unlock(&queuemutex);
    sem_post(&semfull); // signal ke data aa gaya
    return 0;
}

int dequeue(Chunk* c)
{
    sem_wait(&semfull); // wait for filled slot
    pthread_mutex_lock(&queuemutex);
    *c = workqueue.items[workqueue.head];
    workqueue.head = (workqueue.head + 1) % maxqueue;
    workqueue.count--;
    pthread_mutex_unlock(&queuemutex);
    sem_post(&semempty); // signal ke jagah khali ho gayi
    return 0;
}

void updateaggregation(const string& symbol, double price, double volume)
{
    pthread_mutex_lock(&aggmutex); // mutex lock karo - thread safe
    auto it = aggtab.find(symbol);
    if (it == aggtab.end())
    {
        TickData newdata;
        strncpy(newdata.symbol, symbol.c_str(), 15);
        newdata.symbol[15] = '\0';
        newdata.total_price_volume = price * volume;
        newdata.total_volume = volume;
        newdata.high = price;
        newdata.low = price;
        aggtab[symbol] = newdata;
    }
    else
    {
        it->second.total_price_volume += price * volume;
        it->second.total_volume += volume;
        if (price > it->second.high)
        {
            it->second.high = price;
        }
        if (price < it->second.low)
        {
            it->second.low = price;
        }
    }
    pthread_mutex_unlock(&aggmutex); // mutex unlock karo
}

void* workerthread(void* arg)
{
    int tid = *(static_cast<int*>(arg));
    logmessage("Worker thread " + to_string(tid) + " started");
    Chunk c;
    while (true)
    {
        dequeue(&c);
        if (c.is_eof)
        {
            logmessage("Worker " + to_string(tid) + " received poison pill, exiting");
            break;
        }
        string data(c.data);
        istringstream stream(data);
        string line;
        while (getline(stream, line))
        {
            istringstream linestream(line);
            string symbol, pricestr, volstr;
            if (getline(linestream, symbol, ',') && getline(linestream, pricestr, ',') && getline(linestream, volstr, ','))
            {
                char* end;
                double price = strtod(pricestr.c_str(), &end);
                if (end == pricestr.c_str())
                {
                    continue;
                }
                double volume = strtod(volstr.c_str(), &end);
                if (end == volstr.c_str())
                {
                    continue;
                }
                updateaggregation(symbol, price, volume);
            }
        }
    }
    logmessage("Worker thread " + to_string(tid) + " finished");
    pthread_exit(NULL);
}

void* readerthread(void* arg)
{
    (void)arg;
    logmessage("Reader thread started");
    Chunk c;
    while (!shouldstop)
    {
        int bytesread = read(fifofd, &c, sizeof(c));
        if (bytesread <= 0)
        {
            if (bytesread < 0 && errno == EINTR)
            {
                continue;
            }
            logmessage("FIFO read ended");
            break;
        }
        enqueue(&c);
        if (c.is_eof)
        {
            logmessage("Received EOF chunk from ingester");
            for (int i = 0; i < threadcount; i++)
            {
                Chunk poison;
                memset(&poison, 0, sizeof(poison));
                poison.is_eof = true;
                enqueue(&poison);
            }
            break;
        }
    }
    logmessage("Reader thread finished");
    pthread_exit(NULL);
}

int main(int argc, char* argv[])
{
    if (argc < 5)
    {
        cerr << "Usage: " << argv[0] << " <input_dir> <output_dir> <num_threads> <queue_size>" << endl;
        return EXIT_BAD_ARGS;
    }
    threadcount = stoi(argv[3]);
    maxqueue = stoi(argv[4]);
    if (threadcount <= 0 || threadcount > 50)
    {
        threadcount = 4;
    }
    if (maxqueue <= 0 || maxqueue > MAXQUEUESIZE)
    {
        maxqueue = 10;
    }
    setupsignalhandlers();
    logmessage("Processor starting");
    
    //sleep(5); //Sleep for Testing
    
    cout << "[processor] PID:" << getpid() << " - Thread pool: " << threadcount << " threads, Queue size: " << maxqueue << endl;
    if (sem_init(&semempty, 0, maxqueue) != 0 || sem_init(&semfull, 0, 0) != 0)
    {
        perror("sem_init failed");
        return EXIT_RESOURCE_CREATE_FAIL;
    }
    queueinit();
    logmessage("Opening FIFO for reading");
    fifofd = open(FIFO_PATH, O_RDONLY);
    if (fifofd < 0)
    {
        perror("Failed to open FIFO");
        return EXIT_IO_ERROR;
    }
    logmessage("FIFO opened successfully");
    pthread_t workers[50];
    pthread_attr_t attr;
    int threadids[50];
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
    for (int i = 0; i < threadcount; i++)
    {
        threadids[i] = i;
        if (pthread_create(&workers[i], &attr, workerthread, &threadids[i]) != 0)
        {
            perror("pthread_create failed");
            close(fifofd);
            return EXIT_RESOURCE_CREATE_FAIL;
        }
    }
    pthread_attr_destroy(&attr);
    logmessage("All worker threads created");
    pthread_t reader;
    if (pthread_create(&reader, NULL, readerthread, NULL) != 0)
    {
        perror("pthread_create for reader failed");
        close(fifofd);
        return EXIT_RESOURCE_CREATE_FAIL;
    }
    pthread_join(reader, NULL);
    logmessage("Waiting for worker threads to complete");
    for (int i = 0; i < threadcount; i++)
    {
        pthread_join(workers[i], NULL);
    }
    logmessage("All worker threads joined");
    logmessage("Writing results to shared memory");
    int shmfd = shm_open(SHM_NAME, O_RDWR, 0666); // shared memory open karo
    if (shmfd < 0)
    {
        perror("shm_open failed");
        return EXIT_IO_ERROR;
    }
    SharedMemory* shm = static_cast<SharedMemory*>(mmap(0, sizeof(SharedMemory), PROT_READ | PROT_WRITE, MAP_SHARED, shmfd, 0)); // memory map karo
    if (shm == MAP_FAILED)
    {
        perror("mmap failed");
        close(shmfd);
        return EXIT_IO_ERROR;
    }
    shm->num_records = 0;
    for (const auto& pair : aggtab)
    {
        if (shm->num_records < MAX_SYMBOLS)
        {
            shm->records[shm->num_records] = pair.second;
            shm->num_records++;
        }
    }
    munmap(shm, sizeof(SharedMemory));
    close(shmfd);
    logmessage("Results written to shared memory");
    sem_t* repsem = sem_open(SEM_NAME, 0); // semaphore open karo
    if (repsem != SEM_FAILED)
    {
        sem_post(repsem); // reporter ko signal do
        sem_close(repsem);
        logmessage("Signaled reporter via semaphore");
    }
    close(fifofd);
    sem_destroy(&semempty);
    sem_destroy(&semfull);
    pthread_mutex_destroy(&queuemutex);
    pthread_mutex_destroy(&aggmutex);
    logmessage("Processor exiting cleanly");
    if (shouldstop)
    {
        return EXIT_SIGTERM;
    }
    else
    {
        return EXIT_SUCCESS_CODE;
    }
}

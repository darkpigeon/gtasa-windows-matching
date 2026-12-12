// A counting semaphore for the POSIX layer (win32.cpp's CreateSemaphore, the renderer glue's OS_Semaphore): POSIX's
// unnamed sem_t on Linux. macOS has no unnamed semaphores (sem_init fails with ENOSYS) and no sem_timedwait, so there
// (docs/macos-port.md#platform-layer) it's a count under a mutex and a condition, with the same behaviour.
#pragma once

#include <errno.h>
#include <pthread.h>
#include <time.h>
#if !defined(__APPLE__)
#include <semaphore.h>
#endif

class PortSemaphore
{
public:
    explicit PortSemaphore(unsigned initial)
    {
#if defined(__APPLE__)
        pthread_mutex_init(&lock, NULL);
        pthread_cond_init(&posted, NULL);
        count = initial;
#else
        sem_init(&semaphore, 0, initial);
#endif
    }

    ~PortSemaphore()
    {
#if defined(__APPLE__)
        pthread_cond_destroy(&posted);
        pthread_mutex_destroy(&lock);
#else
        sem_destroy(&semaphore);
#endif
    }

    void Post()
    {
#if defined(__APPLE__)
        pthread_mutex_lock(&lock);
        count++;
        pthread_cond_signal(&posted);
        pthread_mutex_unlock(&lock);
#else
        sem_post(&semaphore);
#endif
    }

    void Wait()
    {
#if defined(__APPLE__)
        pthread_mutex_lock(&lock);
        while (count == 0)
            pthread_cond_wait(&posted, &lock);
        count--;
        pthread_mutex_unlock(&lock);
#else
        while (sem_wait(&semaphore) == -1 && errno == EINTR) {
        }
#endif
    }

    // true if it was taken within the time
    bool WaitFor(unsigned milliseconds)
    {
        struct timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += milliseconds / 1000;
        until.tv_nsec += (long)(milliseconds % 1000) * 1000000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec++;
            until.tv_nsec -= 1000000000L;
        }
#if defined(__APPLE__)
        bool taken = false;
        pthread_mutex_lock(&lock);
        while (count == 0)
            if (pthread_cond_timedwait(&posted, &lock, &until) == ETIMEDOUT)
                break;
        if (count > 0) {
            count--;
            taken = true;
        }
        pthread_mutex_unlock(&lock);
        return taken;
#else
        return sem_timedwait(&semaphore, &until) == 0;
#endif
    }

    int Value()
    {
#if defined(__APPLE__)
        pthread_mutex_lock(&lock);
        int value = (int)count;
        pthread_mutex_unlock(&lock);
        return value;
#else
        int value = 0;
        sem_getvalue(&semaphore, &value);
        return value;
#endif
    }

private:
#if defined(__APPLE__)
    pthread_mutex_t lock;
    pthread_cond_t posted;
    unsigned count;
#else
    sem_t semaphore;
#endif
};

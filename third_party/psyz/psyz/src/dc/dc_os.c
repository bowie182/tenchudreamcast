// Host primitives behind the emulated PS1 kernel, on KOS threads.
#include <kos/mutex.h>
#include <kos/sem.h>
#include <kos/thread.h>
#include <arch/timer.h>
#include <stdlib.h>
#include <psyz/log.h>
#include "../psyz/os.h"

uint64_t Psyz_OsNowUs(void) { return timer_us_gettime64(); }

uintptr_t Psyz_OsThreadSelf(void) { return (uintptr_t)thd_get_current(); }

void* Psyz_OsLockCreate(void) {
    mutex_t* m = malloc(sizeof(*m));
    if (m && mutex_init(m, MUTEX_TYPE_NORMAL) < 0) {
        free(m);
        return NULL;
    }
    return m;
}

void Psyz_OsLock(void* lock) { mutex_lock(lock); }

void Psyz_OsUnlock(void* lock) { mutex_unlock(lock); }

void* Psyz_OsBellCreate(void) {
    semaphore_t* s = malloc(sizeof(*s));
    if (s && sem_init(s, 0) < 0) {
        free(s);
        return NULL;
    }
    return s;
}

// auto-reset: never let the count go above one
void Psyz_OsBellRing(void* bell) {
    if (sem_count(bell) <= 0) {
        sem_signal(bell);
    }
}

void Psyz_OsBellWait(void* bell, uint32_t timeout_us) {
    if (timeout_us == PSYZ_OS_FOREVER) {
        sem_wait(bell);
    } else {
        // KOS times out in ms; 0 would mean forever
        sem_wait_timed(bell, (int)(timeout_us / 1000) + 1);
    }
}

static void* ThreadEntry(void* arg) {
    ((void (*)(void))arg)();
    return NULL;
}

int Psyz_OsThreadStart(void (*fn)(void), const char* name) {
    kthread_attr_t attr = {.create_detached = true, .label = name,
                           .prio = PRIO_DEFAULT - 2}; // above the mixer (dc_audio.c)
    if (!thd_create_ex(&attr, ThreadEntry, (void*)fn)) {
        WARNF("cannot start thread %s", name);
        return -1;
    }
    return 0;
}

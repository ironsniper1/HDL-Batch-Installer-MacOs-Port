/*
 * thsemap_mac.c - replaces pfsshell's subprojects/fakeps2sdk/thsemap.c
 *
 * The original uses named semaphores on macOS and mistakes SEM_FAILED for a
 * valid one, so each failure loses one of its 100 slots for good.
 */
#include <dispatch/dispatch.h>
#include "types.h"
#include "thsemap.h"

#define SEMA_COUNT 100
static dispatch_semaphore_t sem[SEMA_COUNT];

static int valid(int id) { return id >= 0 && id < SEMA_COUNT && sem[id] != NULL; }

int CreateSema(iop_sema_t *sema)
{
    int i;
    (void)sema; /* always used as a mutex, as in the original */
    for (i = 0; i < SEMA_COUNT; ++i)
        if (sem[i] == NULL) {
            /* libdispatch aborts if a semaphore is released below its initial value */
            if ((sem[i] = dispatch_semaphore_create(0)) == NULL)
                return -1;
            dispatch_semaphore_signal(sem[i]);
            return i;
        }
    return -1;
}

int DeleteSema(int id)
{
    if (!valid(id))
        return -1;
    dispatch_release(sem[id]);
    sem[id] = NULL;
    return 0;
}

int WaitSema(int id)
{
    if (!valid(id))
        return -1;
    dispatch_semaphore_wait(sem[id], DISPATCH_TIME_FOREVER);
    return 0;
}

int SignalSema(int id)
{
    if (!valid(id))
        return -1;
    dispatch_semaphore_signal(sem[id]);
    return 0;
}

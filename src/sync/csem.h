#ifndef SYNC_CSEM_H
#define SYNC_CSEM_H

#include <pthread.h>

/* Counting semaphore built only from a mutex and a condition variable (brief §5 B2).
 *   value > 0 : that many csem_wait calls can pass without blocking
 *   value = 0 : csem_wait blocks until someone calls csem_post */
typedef struct {
    pthread_mutex_t lock;  /* protects value */
    pthread_cond_t nonzero; /* signalled when value goes up */
    int value;
} csem_t;

void csem_init(csem_t *s, int value);
void csem_wait(csem_t *s);  /* P / down: wait until value > 0, then value-- */
void csem_post(csem_t *s);  /* V / up:   value++, wake one waiter */
void csem_destroy(csem_t *s);

#endif

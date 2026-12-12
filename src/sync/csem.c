#include "sync/csem.h"

#include <assert.h>

void csem_init(csem_t *s, int value)
{
    assert(value >= 0);
    pthread_mutex_init(&s->lock, NULL);
    pthread_cond_init(&s->nonzero, NULL);
    s->value = value;
}

void csem_wait(csem_t *s)
{
    pthread_mutex_lock(&s->lock);
    /* "while", not "if": after waking up, another thread may have taken the
     * unit first (or the wakeup was spurious), so check again. */
    while (s->value == 0)
        pthread_cond_wait(&s->nonzero, &s->lock);
    s->value--;
    pthread_mutex_unlock(&s->lock);
}

void csem_post(csem_t *s)
{
    pthread_mutex_lock(&s->lock);
    s->value++;
    pthread_cond_signal(&s->nonzero);
    pthread_mutex_unlock(&s->lock);
}

void csem_destroy(csem_t *s)
{
    pthread_mutex_destroy(&s->lock);
    pthread_cond_destroy(&s->nonzero);
}

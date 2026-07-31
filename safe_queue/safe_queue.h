#ifndef SAFE_QUEUE_H
#define SAFE_QUEUE_H

#include <pthread.h>

struct SAFE_QUEUE {
    int *data;
    int front;
    int rear;
    int capacity;
    int size;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    int stop;
};

void safe_queue_init(struct SAFE_QUEUE *queue, int capacity);
void safe_queue_destroy(struct SAFE_QUEUE *queue);
int safe_queue_enqueue(struct SAFE_QUEUE *queue, int value);
int safe_queue_dequeue(struct SAFE_QUEUE *queue);

#endif // SAFE_QUEUE_H

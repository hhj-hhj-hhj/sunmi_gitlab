#include "safe_queue.h"
#include <stdlib.h>

void safe_queue_init(struct SAFE_QUEUE *queue, int capacity) {
    queue->data = (int *)malloc(capacity * sizeof(int));
    queue->front = 0;
    queue->rear = 0;
    queue->capacity = capacity;
    queue->size = 0;
    queue->stop = 0;
    pthread_mutex_init(&queue->mutex, NULL);
    pthread_cond_init(&queue->not_empty, NULL);
}

void safe_queue_destroy(struct SAFE_QUEUE *queue) {
    free(queue->data);
    pthread_mutex_destroy(&queue->mutex);
    pthread_cond_destroy(&queue->not_empty);
}

int safe_queue_enqueue(struct SAFE_QUEUE *queue, int value) {
    pthread_mutex_lock(&queue->mutex);
    if (queue->size == queue->capacity) {
        pthread_mutex_unlock(&queue->mutex);
        return -1; // 满了
    }
    queue->data[queue->rear] = value;
    queue->rear = (queue->rear + 1) % queue->capacity;
    queue->size++;
    pthread_cond_signal(&queue->not_empty);
    pthread_mutex_unlock(&queue->mutex);
    return 0;
}

int safe_queue_dequeue(struct SAFE_QUEUE *queue) {
    pthread_mutex_lock(&queue->mutex);
    while (queue->size == 0 && !queue->stop) {
        pthread_cond_wait(&queue->not_empty, &queue->mutex);
    }
    if(queue->stop && queue->size == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }
    int value = -1;
    if (queue->size > 0) {
        value = queue->data[queue->front];
        queue->front = (queue->front + 1) % queue->capacity;
        queue->size--;
    }
    pthread_mutex_unlock(&queue->mutex);
    return value;
}
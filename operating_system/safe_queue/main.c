#define _POSIX_C_SOURCE 199309L

#include "safe_queue.h"
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <unistd.h>

#define QUEUE_CAPACITY 1000
#define EnqueCount 1200 // 入队长度

struct TEST_INPUT {
    char c;
    int value;
};

struct THREAD_ARGS_T {
    int *drop;
    int *drop_count;
    pthread_mutex_t *drop_mutex;
    struct SAFE_QUEUE *queue;
    int begin;
    int end;
    int *comsumed;
    int *comsumed_count;
    pthread_mutex_t *comsumed_mutex;
};

struct TEST_INPUT test_cases[2 * QUEUE_CAPACITY];

void m_sleep(unsigned int msec) {
    struct timespec req = {
        .tv_sec = msec / 1000,                  // 秒
        .tv_nsec = (msec % 1000) * 1000000L     // 纳秒
    };
    nanosleep(&req, NULL);
}

void* enqueue_test(void* args) {
    struct THREAD_ARGS_T *thread_args = (struct THREAD_ARGS_T *)args;
    struct SAFE_QUEUE *queue = thread_args->queue;
    int begin = thread_args->begin;
    int end = thread_args->end;

    for (int i = begin; i < end; i+=4) {
        int ret = safe_queue_enqueue(queue, i);
        if (ret == -1) {
            pthread_mutex_lock(thread_args->drop_mutex);
            thread_args->drop[(*thread_args->drop_count)++] = i;
            pthread_mutex_unlock(thread_args->drop_mutex);
        }
        m_sleep(1); // 模拟生产者需要时间，否则瞬间跑完
    }
    return NULL;
}


void* dequeue_test(void* args) {
    struct THREAD_ARGS_T *thread_args = (struct THREAD_ARGS_T *)args;
    struct SAFE_QUEUE *queue = thread_args->queue;

    while (1) {
        int value = safe_queue_dequeue(queue);
        if (value == -1) {
            break; // 队列已停止且为空，退出循环
        }
        pthread_mutex_lock(thread_args->comsumed_mutex);
        thread_args->comsumed[(*thread_args->comsumed_count)++] = value;
        pthread_mutex_unlock(thread_args->comsumed_mutex);  

        m_sleep(1); // 模拟消费者需要时间，否则瞬间跑完
    }
    return NULL;
}

int cmp(const void *a, const void *b) {
    return (*(int*)a - *(int*)b);
}

int main() {
    struct SAFE_QUEUE queue;
    safe_queue_init(&queue, QUEUE_CAPACITY);
    int drop[QUEUE_CAPACITY * 2] = {0}; // 用于存储丢弃的元素
    int drop_count = 0;
    int comsumed[QUEUE_CAPACITY * 2] = {0}; // 用于存储出队的元素
    int comsumed_count = 0;

    pthread_mutex_t drop_mutex;
    pthread_mutex_init(&drop_mutex, NULL);

    pthread_mutex_t comsumed_mutex;
    pthread_mutex_init(&comsumed_mutex, NULL);
    int check_array[QUEUE_CAPACITY * 2] = {0}; // 用于检查数据完整性

    /*测试接口正确性*/
    printf("测试多线程入队及丢弃正确性"); // 1200个入队，应该有200个丢弃。入队数据设置为0-1199，最后检查队列和丢弃数据是否正确
    const int thread_count = 4;
    pthread_t only_producer[thread_count];
    struct THREAD_ARGS_T thread_args[thread_count];
    for(int i = 0; i < thread_count; i++) {
        thread_args[i] = (struct THREAD_ARGS_T) {
            .drop = drop,
            .drop_count = &drop_count,
            .drop_mutex = &drop_mutex,
            .queue = &queue,
            .begin = i,
            .end = EnqueCount
        };
        pthread_create(&only_producer[i], NULL, enqueue_test, (void*)&thread_args[i]);
    }
    for(int i = 0; i < thread_count; i++) {
        pthread_join(only_producer[i], NULL);
    }
    printf("丢弃的元素数量为：%d\n", drop_count);
    printf("队列中元素数量为：%d\n", queue.size);
    if(drop_count + queue.size != EnqueCount) {
        printf("测试失败：丢弃数量和队列数量不等于入队总数\n");
    } else {
        printf("数据数量正确：丢弃数量和队列数量等于入队总数\n");
        FILE *file = fopen("test_output.txt", "w");
        fprintf(file, "丢弃的元素数量为：%d， 分别为：\n", drop_count);
        memset(check_array, 0, sizeof(check_array));
        for(int i = 0; i < drop_count; i++) {
            check_array[i] = drop[i];
            if(i % 20 == 0 && i != 0) {
                fprintf(file, "\n");
            }
            fprintf(file, "%-4d ", drop[i]);
        }
        int queue_size = queue.size;
        fprintf(file, "\n队列中元素数量为：%d， 分别为：\n", queue_size);
        for(int i = 0; i < queue_size; i++) {
            int value = safe_queue_dequeue(&queue);
            if(value == -1) {
                printf("测试失败：队列中元素数量不正确\n");
                break;
            }
            check_array[drop_count + i] = value;
            if(i % 20 == 0 && i != 0) {
                fprintf(file, "\n");
            }
            fprintf(file, "%-4d ", value);
        }
        qsort(check_array, EnqueCount, sizeof(int), cmp);
        int test_passed = 1;
        for(int i = 0; i < EnqueCount; i++) {
            if(check_array[i] != i) {
                printf("测试失败：数据不完整或有重复，第一个缺失或重复的元素为：%d\n", i);
                test_passed = 0;
                break;
            }
        }
        if(test_passed) {
            printf("测试通过：队列数据与丢弃数据合并后无缺失、无重复\n");
        }
        fclose(file);
    }

    printf("\n\n");

    /*输入输出一起测试 4个入队线程，两个出队线程， 一共入队2000个数据，0 - 1999，最后检查数据正确性*/
    memset(drop, 0, sizeof(drop));
    drop_count = 0;
    printf("测试多线程入队和出队同时进行正确性\n");
    pthread_t producers[4], consumers[2];
    for(int i = 0; i < 4; i++) {
        thread_args[i] = (struct THREAD_ARGS_T) {
            .drop = drop,
            .drop_count = &drop_count,
            .drop_mutex = &drop_mutex,
            .queue = &queue,
            .begin = i,
            .end = QUEUE_CAPACITY * 2,
            .comsumed = comsumed,
            .comsumed_count = &comsumed_count,
            .comsumed_mutex = &comsumed_mutex
        };
    }
    // 先创建消费者让其阻塞等待，再创建生产者
    for(int i = 0; i < 2; i++) {
        pthread_create(&consumers[i], NULL, dequeue_test, (void*)&thread_args[i]);
    }
    for(int i = 0; i < 4; i++) {
        pthread_create(&producers[i], NULL, enqueue_test, (void*)&thread_args[i]);
    }
    // 等待生产者线程完成
    for(int i = 0; i < 4; i++) {
        pthread_join(producers[i], NULL);
    }
    sleep(1); // 等待消费者线程处理完队列中的数据

    // 设置停止标志，通知消费者线程退出
    queue.stop = 1;
    // 假装有数据，通知消费者线程，避免它们一直阻塞
    pthread_cond_broadcast(&queue.not_empty);
    for(int i = 0; i < 2; i++) {
        pthread_join(consumers[i], NULL);
    }
    printf("丢弃的元素数量为：%d\n", drop_count);
    printf("队列中剩余元素数量为：%d\n", queue.size);
    printf("出队线程总共出队的元素数量为：%d\n", comsumed_count);
    FILE *file = fopen("test2_output.txt", "w");
    if(comsumed_count + drop_count + queue.size != QUEUE_CAPACITY * 2) {
        printf("测试失败：数据前后数量不正确\n");
    } else {
        printf("数据数量正确：出队数量与丢弃数量和队列剩余数量之和等于入队总数\n");
        fprintf(file, "丢弃的元素数量为：%d， 分别为：\n", drop_count);
        memset(check_array, 0, sizeof(check_array));
        for(int i = 0; i < drop_count; i++) {
            check_array[i] = drop[i];
            if(i % 20 == 0 && i != 0) {
                fprintf(file, "\n");
            }
            fprintf(file, "%-4d ", drop[i]);
        }
        int queue_size = queue.size;
        fprintf(file, "\n队列中元素数量为：%d， 分别为：\n", queue_size);
        for(int i = 0; i < queue_size;  i++) {
            int value = safe_queue_dequeue(&queue);
            if(value == -1) {
                printf("测试失败：队列中元素数量不正确\n");
                break;
            }
            check_array[drop_count + i] = value;
            if(i % 20 == 0 && i != 0) {
                fprintf(file, "\n");
            }
            fprintf(file, "%-4d ", value);
        }
        fprintf(file, "\n出队的元素数量为：%d， 分别为：\n", comsumed_count);
        for(int i = 0; i < comsumed_count; i++) {
            check_array[drop_count + queue_size + i] = comsumed[i];
            if(i % 20 == 0 && i != 0) {
                fprintf(file, "\n");
            }
            fprintf(file, "%-4d ", comsumed[i]);
        }

        qsort(check_array, QUEUE_CAPACITY * 2, sizeof(int), cmp);
        int test_passed = 1;
        for(int i = 0; i < QUEUE_CAPACITY * 2; i++) {
            if(check_array[i] != i) {
                printf("测试失败：数据不完整或有重复，第一个缺失或重复的元素为：%d\n", i);
                test_passed = 0;
                break;
            }
        }
        if(test_passed) {
            printf("测试通过：队列数据与丢弃数据合并后无缺失、无重复\n");
        }
        fclose(file);
    }

    safe_queue_destroy(&queue);
    pthread_mutex_destroy(&drop_mutex);
    pthread_mutex_destroy(&comsumed_mutex);
    
    return 0;
}
#include "job_queue.h"
#include <stdlib.h>


void init_queue(JobQueue *q) {
    q->front = q->rear = NULL;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->cond, NULL);
}

void enqueue(JobQueue *q, Job *job) {
    pthread_mutex_lock(&q->mutex);

    job->next = NULL;
    if (q->rear == NULL) {
        q->front = q->rear = job;
    } else {
        q->rear->next = job;
        q->rear = job;
    }

    pthread_cond_signal(&q->cond);
    pthread_mutex_unlock(&q->mutex);
}

Job* dequeue(JobQueue *q) {
    pthread_mutex_lock(&q->mutex);

    while (q->front == NULL)
        pthread_cond_wait(&q->cond, &q->mutex);

    Job *job = q->front;
    q->front = q->front->next;
    if (q->front == NULL) q->rear = NULL;

    pthread_mutex_unlock(&q->mutex);
    return job;
}
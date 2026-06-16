#ifndef JOB_QUEUE_H
#define JOB_QUEUE_H

#include <pthread.h>

#define MAX_CODE 4096

typedef struct Job {

    int jobId;
    char username[50];
    char job_name[50];
    char language[20];
    char status[20];
    char output[1024];
    char code[MAX_CODE];
    int client_socket;
    struct Job *next;
    
} Job;

typedef struct {
    Job *front;
    Job *rear;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
} JobQueue;

void init_queue(JobQueue *q);
void enqueue(JobQueue *q, Job *job);
Job* dequeue(JobQueue *q);

#endif
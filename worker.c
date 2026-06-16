#include "worker.h"
#include "executor.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/socket.h>

extern int pipe_read_fd;

void* worker_thread(void *arg) {
    (void)arg; 
    while (1) {
        Job *job = NULL;

       
        ssize_t n = read(pipe_read_fd, &job, sizeof(Job*));
        if (n != sizeof(Job*) || job == NULL)
            continue; 
        strcpy(job->status, "RUNNING");

        char output[1024] = {0};
        execute_code(job->code, job->language, job->jobId, output);

        strcpy(job->status, "DONE");
        strncpy(job->output, output, 1023);
        job->output[1023] = '\0';

        
        send(job->client_socket, output, strlen(output), 0);
        close(job->client_socket);
        free(job); 
    }

    return NULL;
}
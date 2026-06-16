#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#include "job_queue.h"
#include "worker.h"
#include "auth.h"
#include "logger.h"
#include "history.h"
#include "users.h"

#define PORT 8080

int job_id = 0;
int guest_count = 0;
pthread_mutex_t guest_mutex = PTHREAD_MUTEX_INITIALIZER;

int pipe_read_fd  = -1;
int pipe_write_fd = -1;

void* handle_client(void *arg) {
    int client_socket = *(int*)arg;
    free(arg);

    int role;
    char username[50];
    char password[50];
    char command[20];

    if (recv(client_socket, &role,     sizeof(role),     0) <= 0) goto cleanup;
    if (recv(client_socket, username,  sizeof(username),  0) <= 0) goto cleanup;
    if (recv(client_socket, password,  sizeof(password),  0) <= 0) goto cleanup;
    if (recv(client_socket, command,   sizeof(command),   0) <= 0) goto cleanup;

    add_user(username, role);

    // Admin authentication 
    if (role == 2) {
        if (!check_admin_credentials(username, password)) {
            char msg[] = "Invalid admin credentials\n";
            send(client_socket, msg, strlen(msg), 0);
            goto cleanup;
        }
    }

    //ADMIN: VIEW USERS
    if (strcmp(command, "VIEW_USERS") == 0) {
        if (role != 2) {
            char msg[] = "Access Denied\n";
            send(client_socket, msg, strlen(msg), 0);
        } else {
            send_active_users(client_socket);
        }
        goto cleanup;
    }

    //HISTORY 
    if (strcmp(command, "SHOW_HISTORY") == 0) {
        if (role == 0) {
            char msg[] = "Access Denied: Guests cannot view history.\n";
            send(client_socket, msg, strlen(msg), 0);
        } else {
            send_user_history(client_socket, username, role);
        }
        goto cleanup;
    }

    //Admin cannot submit 
    if (role == 2 && strcmp(command, "SUBMIT") == 0) {
        char msg[] = "Admins are not allowed to submit jobs.\n";
        send(client_socket, msg, strlen(msg), 0);
        goto cleanup;
    }

    //Guest limit — check atomically, send error OR "OK" before recving job data 
    if (role == 0) {
        pthread_mutex_lock(&guest_mutex);
        if (guest_count >= 2) {
            pthread_mutex_unlock(&guest_mutex);
            char msg[] = "ERROR: Guest limit reached (max 2 jobs). Try again later.\n";
            send(client_socket, msg, strlen(msg), 0);
            goto cleanup;
        }
        guest_count++;
        pthread_mutex_unlock(&guest_mutex);
    }

    //Send OK so client knows it can proceed to send job details 
    {
        char ok[] = "OK\n";
        send(client_socket, ok, strlen(ok), 0);
    }

    // Receive job data 
    char job_name[50], language[20], code[4096];

    if (recv(client_socket, job_name,  sizeof(job_name),  0) <= 0) goto cleanup;
    if (recv(client_socket, language,  sizeof(language),  0) <= 0) goto cleanup;
    if (recv(client_socket, code,      sizeof(code),      0) <= 0) goto cleanup;

    //Create job
    Job *job = malloc(sizeof(Job));
    if (!job) goto cleanup;

    job->jobId = job_id++;
    strcpy(job->username, username);
    strcpy(job->job_name, job_name);
    strcpy(job->language, language);
    strcpy(job->status,   "WAITING");
    strcpy(job->code,     code);
    job->client_socket = client_socket;

    if (write(pipe_write_fd, &job, sizeof(Job*)) != sizeof(Job*)) {
        free(job);
        char msg[] = "Server error: pipe write failed\n";
        send(client_socket, msg, strlen(msg), 0);
        goto cleanup;
    }

    add_to_history(job);

    char logmsg[200];
    snprintf(logmsg, sizeof(logmsg),
             "User %s submitted job %d (%s) via pipe IPC",
             username, job->jobId, job->language);
    log_event(logmsg);

    return NULL;

cleanup:
    remove_user(username);
    close(client_socket);
    return NULL;
}

int main() {
    int server_fd, *client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_size;

    int pipefd[2];
    if (pipe(pipefd) < 0) { perror("pipe"); exit(1); }
    pipe_read_fd  = pipefd[0];
    pipe_write_fd = pipefd[1];

    pthread_t workers[3];
    for (int i = 0; i < 3; i++)
        pthread_create(&workers[i], NULL, worker_thread, NULL);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    server_addr.sin_family      = AF_INET;
    server_addr.sin_port        = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed"); exit(1);
    }
    if (listen(server_fd, 5) < 0) {
        perror("Listen failed"); exit(1);
    }

    printf("Server running on port %d...\n", PORT);

    while (1) {
        client_socket  = malloc(sizeof(int));
        addr_size      = sizeof(client_addr);
        *client_socket = accept(server_fd, (struct sockaddr*)&client_addr, &addr_size);

        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, client_socket);
    }

    return 0;
}
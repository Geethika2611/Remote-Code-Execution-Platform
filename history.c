#include "history.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/socket.h>

typedef struct UserHistory {
    char username[50];
    Job *jobs;
    struct UserHistory *next;
} UserHistory;

UserHistory *history_head = NULL;
pthread_mutex_t history_mutex = PTHREAD_MUTEX_INITIALIZER;

// add job
void add_to_history(Job *job) {
    pthread_mutex_lock(&history_mutex);

    UserHistory *user = history_head;
    while (user != NULL) {
        if (strcmp(user->username, job->username) == 0)
            break;
        user = user->next;
    }

    if (user == NULL) {
        user = (UserHistory*)malloc(sizeof(UserHistory));
        strcpy(user->username, job->username);
        user->jobs = NULL;
        user->next = history_head;
        history_head = user;
    }

    job->next = user->jobs;
    user->jobs = job;

    pthread_mutex_unlock(&history_mutex);
}

//count jobs per user
int get_user_job_count(const char *username) {
    pthread_mutex_lock(&history_mutex);

    UserHistory *user = history_head;
    while (user != NULL) {
        if (strcmp(user->username, username) == 0) {
            int count = 0;
            Job *job = user->jobs;

            while (job != NULL) {
                count++;
                job = job->next;
            }

            pthread_mutex_unlock(&history_mutex);
            return count;
        }
        user = user->next;
    }

    pthread_mutex_unlock(&history_mutex);
    return 0;
}

//send history
void send_user_history(int client_socket, char *username, int role) {
    pthread_mutex_lock(&history_mutex);

    char response[4096] = "";
    UserHistory *user = history_head;

    while (user != NULL) {

        /* USER: only their history */
        if (role == 1 && strcmp(user->username, username) != 0) {
            user = user->next;
            continue;
        }

        /* GUEST: no history */
        if (role == 0) {
            break;
        }

        Job *job = user->jobs;

        if (job != NULL) {
            char header[100];
            snprintf(header, sizeof(header), "User: %s\n", user->username);
            strcat(response, header);

            while (job != NULL) {
                char temp[512];
                snprintf(temp, sizeof(temp),
                    "  JobID:%d | Name:%s | Lang:%s | Status:%s\n  Output: %.50s\n\n",
                    job->jobId,
                    job->job_name,
                    job->language,
                    job->status,
                    job->output
                );
                strcat(response, temp);
                job = job->next;
            }
        }

        user = user->next;
    }

    pthread_mutex_unlock(&history_mutex);

    send(client_socket, response, strlen(response), 0);
}
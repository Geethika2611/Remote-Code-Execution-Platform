#include "users.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/socket.h>

typedef struct UserNode {
    char username[50];
    int role;
    struct UserNode *next;
} UserNode;

UserNode *head = NULL;
pthread_mutex_t users_mutex = PTHREAD_MUTEX_INITIALIZER;

void add_user(const char *username, int role) {
    
    pthread_mutex_lock(&users_mutex);

    UserNode *curr = head;
    while (curr) {
        if (strcmp(curr->username, username) == 0) {
            pthread_mutex_unlock(&users_mutex);
            return; // already exists → do not add again
        }
        curr = curr->next;
    }

    /* Add new user */
    UserNode *new_user = (UserNode*)malloc(sizeof(UserNode));
    strcpy(new_user->username, username);
    new_user->role = role;
    new_user->next = head;
    head = new_user;
    pthread_mutex_unlock(&users_mutex);
    /* End of critical section. */
}

void remove_user(const char *username) {
    
    pthread_mutex_lock(&users_mutex);

    UserNode *curr = head, *prev = NULL;

    while (curr) {
        if (strcmp(curr->username, username) == 0) {
            if (prev)
                prev->next = curr->next;
            else
                head = curr->next;
            free(curr);
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    pthread_mutex_unlock(&users_mutex);
    //end of cs
}

void send_active_users(int client_socket) {
    
    pthread_mutex_lock(&users_mutex);

    char response[1024] = "Active Users:\n";

    UserNode *curr = head;

    while (curr) {
        char temp[100];
        snprintf(temp, sizeof(temp),
                 "User: %s | Role: %d\n",
                 curr->username, curr->role);
        strcat(response, temp);
        curr = curr->next;
    }

    pthread_mutex_unlock(&users_mutex);
   

    send(client_socket, response, strlen(response), 0);
}

int user_exists(const char *username) {
    pthread_mutex_lock(&users_mutex);

    UserNode *curr = head;
    while (curr) {
        if (strcmp(curr->username, username) == 0) {
            pthread_mutex_unlock(&users_mutex);
            return 1;
        }
        curr = curr->next;
    }

    pthread_mutex_unlock(&users_mutex);
    return 0;
}
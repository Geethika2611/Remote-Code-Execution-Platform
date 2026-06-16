#ifndef HISTORY_H
#define HISTORY_H

#include "job_queue.h"

int get_user_job_count(const char *username);

void add_to_history(Job *job);
void send_user_history(int client_socket, char *username, int role);

#endif
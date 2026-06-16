#ifndef USERS_H
#define USERS_H

void add_user(const char *username, int role);
void remove_user(const char *username);
void send_active_users(int client_socket);
int  user_exists(const char *username);

#endif
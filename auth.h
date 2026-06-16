#ifndef AUTH_H
#define AUTH_H

/*
 * Hardcoded the admin credentials.
 * Can change these defines to update the admin username/password.
 */

#define ADMIN_USERNAME "admin"
#define ADMIN_PASSWORD "admin123"

int check_admin_credentials(const char *username, const char *password);

#endif
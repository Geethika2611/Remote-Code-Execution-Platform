#include <string.h>
#include "auth.h"

int check_admin_credentials(const char *username, const char *password) {

    // Hardcoding admin credentials
    if (strcmp(username, "admin") == 0 &&
        strcmp(password, "admin123") == 0) {
        return 1;
    }

    return 0;
}
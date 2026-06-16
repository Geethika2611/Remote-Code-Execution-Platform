#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <time.h>

#define MAX_LOG_SIZE 256

/*
 * log_event: appends a timestamped log line to system_logs.txt.
 *
 * Uses flock(LOCK_EX) for mutual exclusion so concurrent worker threads
 * can call log_event without interleaving their output (race condition /
 * lost update prevention).  flock is advisory and per-open-file-description,
 * which is correct here because every call opens a fresh fd.
 */
void log_event(const char *msg) {
    if (!msg) return;

    int fd = open("system_logs.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;

    if (flock(fd, LOCK_EX) < 0) {
        close(fd);
        return;
    }

    char buffer[MAX_LOG_SIZE + 64];
    time_t now = time(NULL);
    int len = snprintf(buffer, sizeof(buffer), "[%ld] %s\n", now, msg);

    /* snprintf returns the number of bytes that would have been written;
       only write if it fit entirely in the buffer */
    if (len > 0 && len < (int)sizeof(buffer))
        write(fd, buffer, (size_t)len);

    flock(fd, LOCK_UN);
    close(fd);
}
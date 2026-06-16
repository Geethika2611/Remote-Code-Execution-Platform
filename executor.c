#include "executor.h"
#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <time.h>

#define MAX_CODE_SIZE   4096
#define MAX_CMD_SIZE    512
#define MAX_OUT_SIZE    1024
#define MAX_LOG_SIZE    256
#define MAX_CLASS_SIZE  50
#define EXEC_TIMEOUT    3


int replace_main_class(char *code, size_t code_buf_size, const char *new_class) {
    if (!code || !new_class) return -1;

    size_t new_len    = strlen(new_class);
    size_t old_len    = 4; /* strlen("Main") */
    size_t code_len   = strlen(code);

    char *pos = code;
    while ((pos = strstr(pos, "Main")) != NULL) {
        /* Whole-word check: must not be preceded/followed by an identifier char */
        int before_ok = (pos == code)         || (!isalnum((unsigned char)*(pos - 1)) && *(pos - 1) != '_');
        int after_ok  = !isalnum((unsigned char)*(pos + old_len)) && *(pos + old_len) != '_';

        if (before_ok && after_ok) {
            /* Check that the replacement fits in the buffer */
            size_t new_code_len = code_len - old_len + new_len;
            if (new_code_len + 1 > code_buf_size) return -1;

            memmove(pos + new_len, pos + old_len, code_len - (size_t)(pos - code) - old_len + 1);
            memcpy(pos, new_class, new_len);
            return 0; /* replaced exactly one occurrence */
        }
        pos += old_len;
    }
    return 0; /* nothing to replace — not an error */
}

int write_with_lock(const char *filename, const char *code, char *output) {
    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        snprintf(output, MAX_OUT_SIZE, "File creation failed: %s", filename);
        return -1;
    }

    if (flock(fd, LOCK_EX) < 0) {
        snprintf(output, MAX_OUT_SIZE, "Lock acquisition failed");
        close(fd);
        return -1;
    }

    size_t total   = strlen(code);
    size_t written = 0;
    while (written < total) {
        ssize_t n = write(fd, code + written, total - written);
        if (n < 0) {
            flock(fd, LOCK_UN);
            close(fd);
            snprintf(output, MAX_OUT_SIZE, "Write error");
            return -1;
        }
        written += (size_t)n;
    }

    fsync(fd);

    flock(fd, LOCK_UN);
    close(fd);
    return 0;
}

//read with lock
void read_with_lock(const char *filename, char *output) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        snprintf(output, MAX_OUT_SIZE, "Execution failed (output file missing)");
        return;
    }

    if (flock(fd, LOCK_SH) < 0) {
        snprintf(output, MAX_OUT_SIZE, "Lock acquisition failed");
        close(fd);
        return;
    }

    ssize_t n = read(fd, output, MAX_OUT_SIZE - 1);
    output[(n > 0) ? n : 0] = '\0';

    flock(fd, LOCK_UN);
    close(fd);
}

//cleanup helper
static void cleanup_files(const char **paths, int count) {
    for (int i = 0; i < count; i++)
        if (paths[i]) unlink(paths[i]);
}

//execution
void execute_code(const char *code_input, const char *language, int jobId, char *output) {

    //input validation
    if (!code_input || !language || !output) return;

    size_t input_len = strlen(code_input);
    if (input_len == 0 || input_len >= MAX_CODE_SIZE) {
        snprintf(output, MAX_OUT_SIZE, "Invalid code length");
        return;
    }

    //local copies
    char code[MAX_CODE_SIZE];
    strncpy(code, code_input, MAX_CODE_SIZE - 1);
    code[MAX_CODE_SIZE - 1] = '\0';

    char lang[20];
    strncpy(lang, language, sizeof(lang) - 1);
    lang[sizeof(lang) - 1] = '\0';
    for (int i = 0; lang[i]; i++)
        lang[i] = (char)tolower((unsigned char)lang[i]);

    //Per-job file names (integer jobId — no user data in paths)
    char source[128], exec_bin[128], out_file[128], err_file[128], cmd[MAX_CMD_SIZE];
    char logmsg[MAX_LOG_SIZE];

    snprintf(out_file, sizeof(out_file), "out_%d.txt",  jobId);
    snprintf(err_file, sizeof(err_file), "err_%d.txt",  jobId);

    // C
    if (strcmp(lang, "c") == 0) {

        snprintf(source,   sizeof(source),   "temp_%d.c",   jobId);
        snprintf(exec_bin, sizeof(exec_bin), "temp_%d.out", jobId);

        if (write_with_lock(source, code, output) < 0) return;

        snprintf(logmsg, sizeof(logmsg), "Job %d (C) submitted", jobId);
        log_event(logmsg);

        // Compile 
        snprintf(cmd, sizeof(cmd), "gcc %s -o %s 2>%s", source, exec_bin, err_file);
        system(cmd);

        snprintf(logmsg, sizeof(logmsg), "Job %d compilation done", jobId);
        log_event(logmsg);

        // Run with timeout; redirect both stdout and stderr 
        snprintf(cmd, sizeof(cmd),
                 "timeout %d ./%s >%s 2>>%s",
                 EXEC_TIMEOUT, exec_bin, out_file, err_file);
        system(cmd);

        const char *to_clean[] = { source, exec_bin };
        cleanup_files(to_clean, 2);
    }

    // python
    else if (strcmp(lang, "python") == 0 || strcmp(lang, "py") == 0) {

        snprintf(source, sizeof(source), "temp_%d.py", jobId);

        if (write_with_lock(source, code, output) < 0) return;

        snprintf(logmsg, sizeof(logmsg), "Job %d (Python) submitted", jobId);
        log_event(logmsg);

        snprintf(cmd, sizeof(cmd),
                 "timeout %d python3 %s >%s 2>%s",
                 EXEC_TIMEOUT, source, out_file, err_file);
        system(cmd);

        const char *to_clean[] = { source };
        cleanup_files(to_clean, 1);
    }

    // java
    else if (strcmp(lang, "java") == 0) {

        char classname[MAX_CLASS_SIZE];
        snprintf(classname, sizeof(classname), "Main%d", jobId);

        if (replace_main_class(code, MAX_CODE_SIZE, classname) < 0) {
            snprintf(output, MAX_OUT_SIZE, "Class rename overflow");
            return;
        }

        snprintf(source, sizeof(source), "%s.java", classname);

        if (write_with_lock(source, code, output) < 0) return;

        snprintf(logmsg, sizeof(logmsg), "Job %d (Java) submitted", jobId);
        log_event(logmsg);

        snprintf(cmd, sizeof(cmd), "javac %s 2>%s", source, err_file);
        system(cmd);

        snprintf(cmd, sizeof(cmd),
                 "timeout %d java %s >%s 2>>%s",
                 EXEC_TIMEOUT, classname, out_file, err_file);
        system(cmd);

        /* Clean up .java and .class files */
        char class_file[128];
        snprintf(class_file, sizeof(class_file), "%s.class", classname);
        const char *to_clean[] = { source, class_file };
        cleanup_files(to_clean, 2);
    }

    else {
        snprintf(output, MAX_OUT_SIZE, "Unsupported language: %s", lang);
        return;
    }

    // read output
    read_with_lock(out_file, output);

    /* If output is empty, try to surface the error file instead */
    if (output[0] == '\0')
        read_with_lock(err_file, output);

    /* Clean up output/error files */
    const char *to_clean[] = { out_file, err_file };
    cleanup_files(to_clean, 2);

    snprintf(logmsg, sizeof(logmsg), "Job %d execution finished", jobId);
    log_event(logmsg);
}
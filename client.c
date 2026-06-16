#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080

int main() {
    int sock;
    struct sockaddr_in server_addr;

    sock = socket(AF_INET, SOCK_STREAM, 0);
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);
    connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr));

    int role;
    printf("Enter role (0=guest, 1=user, 2=admin): ");
    fflush(stdout);
    scanf("%d", &role);
    send(sock, &role, sizeof(role), 0);

    char username[50];
    getchar();
    printf("Enter username: ");
    fflush(stdout);
    fgets(username, sizeof(username), stdin);
    username[strcspn(username, "\n")] = 0;
    send(sock, username, sizeof(username), 0);

    char password[50] = "";
    if (role == 2) {
        printf("Enter admin password: ");
        fflush(stdout);
        fgets(password, sizeof(password), stdin);
        password[strcspn(password, "\n")] = 0;
    }
    send(sock, password, sizeof(password), 0);

    char command[20];

    printf("\n=== Remote Code Execution System ===\n");
    if (role == 2) {
        printf("1. View Active Users\n");
        printf("2. View History\n");
    } else {
        printf("1. Submit Job%s\n", role == 0 ? "  (Guest limit: 2 jobs max)" : "");
        if (role != 0) printf("2. View History\n");
    }
    printf("Choice: ");
    fflush(stdout);
    int choice;
    scanf("%d", &choice);

    //admin part
    if (role == 2) {
        if (choice == 1) strcpy(command, "VIEW_USERS");
        else             strcpy(command, "SHOW_HISTORY");
        send(sock, command, sizeof(command), 0);
        char response[4096] = {0};
        recv(sock, response, sizeof(response) - 1, 0);
        printf("\n%s\n", response);
        return 0;
    }

    //history of regular user
    if (choice == 2 && role != 0) {
        strcpy(command, "SHOW_HISTORY");
        send(sock, command, sizeof(command), 0);
        char response[4096] = {0};
        recv(sock, response, sizeof(response) - 1, 0);
        printf("\nHistory:\n%s\n", response);
        return 0;
    }

    //submit job
    strcpy(command, "SUBMIT");
    send(sock, command, sizeof(command), 0);

    /* Wait for server acknowledgment BEFORE asking job details 
       Server sends "OK\n" if allowed, or "ERROR: ..." if guest limit hit */
    char ack[256] = {0};
    ssize_t n = recv(sock, ack, sizeof(ack) - 1, 0);
    if (n <= 0 || strncmp(ack, "OK", 2) != 0) {
        /* Not OK — print the server's error message and exit */
        if (n > 0) printf("\nServer: %s\n", ack);
        else       printf("\nConnection closed by server.\n");
        close(sock);
        return 0;
    }

    // Server said OK — now collect job details 
    char job_name[50], language[20];
    getchar();

    printf("Enter job name: ");
    fflush(stdout);
    fgets(job_name, sizeof(job_name), stdin);
    job_name[strcspn(job_name, "\n")] = 0;
    send(sock, job_name, sizeof(job_name), 0);

    printf("Enter language (c/python/java): ");
    fflush(stdout);
    fgets(language, sizeof(language), stdin);
    language[strcspn(language, "\n")] = 0;
    send(sock, language, sizeof(language), 0);

    int input_choice;
    printf("\nHow do you want to provide code?\n");
    printf("1. Type manually\n");
    printf("2. Provide file path\n");
    printf("Choice: ");
    fflush(stdout);
    scanf("%d", &input_choice);
    getchar();

    char code[4096] = "";

    if (input_choice == 1) {
        char line[256];
        printf("Enter code (type END on a new line to finish):\n");
        fflush(stdout);
        while (1) {
            fgets(line, sizeof(line), stdin);
            if (strncmp(line, "END", 3) == 0) break;
            strcat(code, line);
        }
    } else if (input_choice == 2) {
        char filepath[100];
        printf("Enter file path: ");
        fflush(stdout);
        scanf("%s", filepath);
        FILE *fp = fopen(filepath, "r");
        if (!fp) { printf("File not found\n"); return 0; }
        int bytes = fread(code, 1, sizeof(code) - 1, fp);
        code[bytes] = '\0';
        fclose(fp);
    } else {
        printf("Invalid choice\n");
        return 0;
    }

    send(sock, code, sizeof(code), 0);

    printf("\nWaiting for output...\n");
    fflush(stdout);

    char output[1024] = {0};
    n = recv(sock, output, sizeof(output) - 1, 0);
    if (n <= 0) printf("No response from server.\n");
    else { output[n] = '\0'; printf("\nOutput:\n%s\n", output); }

    close(sock);
    return 0;
}
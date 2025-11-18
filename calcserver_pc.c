#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

#define BUFFER_SIZE 1024
#define PORT 3001

static int use_tcp = 1;

void get_timestamp(char *buffer, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(buffer, size, "%Y/%m/%d %H:%M:%S", t);
}

int calculate(const char *expr, char *result, size_t result_size) {
    int num1, num2, res;
    char op;
    
    if (sscanf(expr, "%d%c%d", &num1, &op, &num2) != 3) {
        snprintf(result, result_size, "ERROR");
        return -1;
    }
    
    switch (op) {
        case '+': res = num1 + num2; break;
        case '-': res = num1 - num2; break;
        case '*': res = num1 * num2; break;
        case '/': 
            if (num2 == 0) {
                snprintf(result, result_size, "ERROR");
                return -1;
            }
            res = num1 / num2;
            break;
        case '%':
            if (num2 == 0) {
                snprintf(result, result_size, "ERROR");
                return -1;
            }
            res = num1 % num2;
            break;
        default:
            snprintf(result, result_size, "ERROR");
            return -1;
    }
    
    snprintf(result, result_size, "%d", res);
    return 0;
}

int run_tcp_server(int port) {
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];
    char result[BUFFER_SIZE];
    char timestamp[64];
    char client_ip[INET_ADDRSTRLEN];
    
    printf("Starting TCP server on port %d...\n", port);
    
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }
    
    if (listen(server_fd, 5) < 0) {
        perror("listen");
        close(server_fd);
        return 1;
    }
    
    printf("Server listening on 10.0.0.1:%d\n", port);
    printf("Waiting for connections...\n\n");
    
    while (1) {
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }
        
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        printf("Client connected from %s:%d\n", client_ip, ntohs(client_addr.sin_port));
        
        while (1) {
            memset(buffer, 0, sizeof(buffer));
            ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
            
            if (n <= 0) {
                printf("Client disconnected\n\n");
                break;
            }
            
            buffer[n] = '\0';
            
            char *newline = strchr(buffer, '\n');
            if (newline) *newline = '\0';
            newline = strchr(buffer, '\r');
            if (newline) *newline = '\0';
            
            get_timestamp(timestamp, sizeof(timestamp));
            printf("> %s client [%s] TCP: %s\n", client_ip, timestamp, buffer);
            
            if (strcmp(buffer, "EXIT") == 0) {
                strcpy(result, "EXIT");
                send(client_fd, result, strlen(result), 0);
                printf("Client requested EXIT\n\n");
                close(client_fd);
                break;
            }
            
            calculate(buffer, result, sizeof(result));
            
            get_timestamp(timestamp, sizeof(timestamp));
            printf("< 10.0.0.1 server [%s] TCP: %s\n", timestamp, result);
            
            send(client_fd, result, strlen(result), 0);
        }
        
        close(client_fd);
    }
    
    close(server_fd);
    return 0;
}

int run_udp_server(int port) {
    int server_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];
    char result[BUFFER_SIZE];
    char timestamp[64];
    char client_ip[INET_ADDRSTRLEN];
    
    printf("Starting UDP server on port %d...\n", port);
    
    server_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }
    
    printf("UDP Server listening on 10.0.0.1:%d\n", port);
    printf("Waiting for datagrams...\n\n");
    
    while (1) {
        memset(buffer, 0, sizeof(buffer));
        ssize_t n = recvfrom(server_fd, buffer, sizeof(buffer) - 1, 0,
                            (struct sockaddr *)&client_addr, &client_len);
        
        if (n < 0) {
            perror("recvfrom");
            continue;
        }
        
        buffer[n] = '\0';
        
        char *newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        newline = strchr(buffer, '\r');
        if (newline) *newline = '\0';
        
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        
        get_timestamp(timestamp, sizeof(timestamp));
        printf("> %s client [%s] UDP: %s\n", client_ip, timestamp, buffer);
        
        if (strcmp(buffer, "EXIT") == 0) {
            strcpy(result, "EXIT");
            sendto(server_fd, result, strlen(result), 0,
                  (struct sockaddr *)&client_addr, client_len);
            printf("Client requested EXIT\n\n");
            break;
        }
        
        calculate(buffer, result, sizeof(result));
        
        get_timestamp(timestamp, sizeof(timestamp));
        printf("< 10.0.0.1 server [%s] UDP: %s\n", timestamp, result);
        
        sendto(server_fd, result, strlen(result), 0,
              (struct sockaddr *)&client_addr, client_len);
    }
    
    close(server_fd);
    return 0;
}

int main(int argc, char *argv[]) {
    int port = PORT;
    
    printf("Calculator Server (PC version)\n");
    printf("===============================\n\n");
    
    for (int i = 1; i < argc - 1; i += 2) {
        if (strcmp(argv[i], "port") == 0) {
            port = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "protocol") == 0) {
            if (strcasecmp(argv[i + 1], "TCP") == 0) {
                use_tcp = 1;
            }
            else if (strcasecmp(argv[i + 1], "UDP") == 0) {
                use_tcp = 0;
            }
        }
    }
    
    printf("Configuration:\n");
    printf("  Protocol: %s\n", use_tcp ? "TCP" : "UDP");
    printf("  Port: %d\n\n", port);
    
    if (use_tcp) {
        return run_tcp_server(port);
    } else {
        return run_udp_server(port);
    }
}

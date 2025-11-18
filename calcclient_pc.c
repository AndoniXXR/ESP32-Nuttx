/****************************************************************************
 * calcclient_pc.c
 *
 * Calculator Client - TCP/UDP client for PC/Linux
 * Compatible with calcserver running on NuttX ESP32
 ****************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include <stdbool.h>

#define BUFFER_SIZE 256
#define DEFAULT_PORT 3001
#define DEFAULT_SERVER "10.0.0.2"

/* Protocol types */
typedef enum {
    PROTO_TCP = 0,
    PROTO_UDP = 1
} protocol_t;

/* Global configuration */
static int g_port = DEFAULT_PORT;
static protocol_t g_protocol = PROTO_TCP;
static char g_server[64] = DEFAULT_SERVER;

/****************************************************************************
 * Name: get_timestamp
 * Description: Get current timestamp in CLF format
 ****************************************************************************/
static void get_timestamp(char *buffer, size_t size)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(buffer, size, "%Y/%m/%d %H:%M:%S", t);
}

/****************************************************************************
 * Name: print_log
 * Description: Print log in CLF format
 ****************************************************************************/
static void print_log(bool outgoing, const char *host, const char *type,
                     const char *protocol, const char *description)
{
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    
    printf("%s %s %s [%s] %s: %s\n",
           outgoing ? "<" : ">",
           host,
           type,
           timestamp,
           protocol,
           description);
    fflush(stdout);
}

/****************************************************************************
 * Name: run_tcp_client
 * Description: Run TCP client
 ****************************************************************************/
static int run_tcp_client(void)
{
    int sockfd;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    char my_ip[INET_ADDRSTRLEN];
    ssize_t n;
    
    printf("Starting TCP client...\n");
    printf("Connecting to %s:%d\n", g_server, g_port);
    
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        fprintf(stderr, "ERROR: socket() failed: %s\n", strerror(errno));
        return -1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(g_port);
    
    if (inet_pton(AF_INET, g_server, &server_addr.sin_addr) <= 0)
    {
        fprintf(stderr, "ERROR: Invalid server address\n");
        close(sockfd);
        return -1;
    }
    
    if (connect(sockfd, (struct sockaddr *)&server_addr, 
                sizeof(server_addr)) < 0)
    {
        fprintf(stderr, "ERROR: connect() failed: %s\n", strerror(errno));
        close(sockfd);
        return -1;
    }
    
    printf("Connected to server %s:%d\n", g_server, g_port);
    
    /* Get local IP */
    struct sockaddr_in local_addr;
    socklen_t addr_len = sizeof(local_addr);
    getsockname(sockfd, (struct sockaddr *)&local_addr, &addr_len);
    inet_ntop(AF_INET, &local_addr.sin_addr, my_ip, sizeof(my_ip));
    
    while (1)
    {
        printf("\nIngrese la operacion a realizar: ");
        fflush(stdout);
        
        if (fgets(buffer, sizeof(buffer), stdin) == NULL)
        {
            break;
        }
        
        /* Remove newline */
        char *newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        
        if (strlen(buffer) == 0)
        {
            continue;
        }
        
        /* Log outgoing request */
        print_log(true, my_ip, "client", "TCP", buffer);
        
        /* Add newline for protocol */
        strcat(buffer, "\n");
        
        /* Send to server */
        if (send(sockfd, buffer, strlen(buffer), 0) < 0)
        {
            fprintf(stderr, "ERROR: send() failed: %s\n", strerror(errno));
            break;
        }
        
        /* Receive response */
        memset(buffer, 0, sizeof(buffer));
        n = recv(sockfd, buffer, sizeof(buffer) - 1, 0);
        
        if (n <= 0)
        {
            printf("Server disconnected\n");
            break;
        }
        
        buffer[n] = '\0';
        
        /* Log incoming response */
        print_log(false, g_server, "server", "TCP", buffer);
        
        /* Check for EXIT */
        if (strcmp(buffer, "EXIT") == 0)
        {
            break;
        }
    }
    
    close(sockfd);
    return 0;
}

/****************************************************************************
 * Name: run_udp_client
 * Description: Run UDP client
 ****************************************************************************/
static int run_udp_client(void)
{
    int sockfd;
    struct sockaddr_in server_addr;
    socklen_t server_len = sizeof(server_addr);
    char buffer[BUFFER_SIZE];
    char my_ip[INET_ADDRSTRLEN];
    ssize_t n;
    
    printf("Starting UDP client...\n");
    printf("Server: %s:%d\n", g_server, g_port);
    
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0)
    {
        fprintf(stderr, "ERROR: socket() failed: %s\n", strerror(errno));
        return -1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(g_port);
    
    if (inet_pton(AF_INET, g_server, &server_addr.sin_addr) <= 0)
    {
        fprintf(stderr, "ERROR: Invalid server address\n");
        close(sockfd);
        return -1;
    }
    
    /* Get local IP */
    struct sockaddr_in local_addr;
    socklen_t addr_len = sizeof(local_addr);
    
    /* Bind to get local address */
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_addr.s_addr = INADDR_ANY;
    local_addr.sin_port = 0;
    bind(sockfd, (struct sockaddr *)&local_addr, sizeof(local_addr));
    
    getsockname(sockfd, (struct sockaddr *)&local_addr, &addr_len);
    inet_ntop(AF_INET, &local_addr.sin_addr, my_ip, sizeof(my_ip));
    
    printf("UDP Client ready\n");
    
    while (1)
    {
        printf("\nIngrese la operacion a realizar: ");
        fflush(stdout);
        
        if (fgets(buffer, sizeof(buffer), stdin) == NULL)
        {
            break;
        }
        
        /* Remove newline */
        char *newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        
        if (strlen(buffer) == 0)
        {
            continue;
        }
        
        /* Log outgoing request */
        print_log(true, my_ip, "client", "UDP", buffer);
        
        /* Add newline for protocol */
        strcat(buffer, "\n");
        
        /* Send to server */
        if (sendto(sockfd, buffer, strlen(buffer), 0,
                  (struct sockaddr *)&server_addr, server_len) < 0)
        {
            fprintf(stderr, "ERROR: sendto() failed: %s\n", strerror(errno));
            break;
        }
        
        /* Receive response */
        memset(buffer, 0, sizeof(buffer));
        n = recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0,
                    (struct sockaddr *)&server_addr, &server_len);
        
        if (n < 0)
        {
            fprintf(stderr, "ERROR: recvfrom() failed: %s\n", strerror(errno));
            break;
        }
        
        buffer[n] = '\0';
        
        /* Log incoming response */
        print_log(false, g_server, "server", "UDP", buffer);
        
        /* Check for EXIT */
        if (strcmp(buffer, "EXIT") == 0)
        {
            break;
        }
    }
    
    close(sockfd);
    return 0;
}

/****************************************************************************
 * Main
 ****************************************************************************/

int main(int argc, char *argv[])
{
    int i;
    
    printf("Calculator Client (PC version)\n");
    printf("===============================\n\n");
    
    /* Parse arguments */
    for (i = 1; i < argc - 1; i += 2)
    {
        if (strcmp(argv[i], "port") == 0)
        {
            g_port = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "protocol") == 0)
        {
            if (strcasecmp(argv[i + 1], "TCP") == 0)
            {
                g_protocol = PROTO_TCP;
            }
            else if (strcasecmp(argv[i + 1], "UDP") == 0)
            {
                g_protocol = PROTO_UDP;
            }
        }
        else if (strcmp(argv[i], "server") == 0)
        {
            strncpy(g_server, argv[i + 1], sizeof(g_server) - 1);
        }
    }
    
    printf("Configuration:\n");
    printf("  Server: %s\n", g_server);
    printf("  Port: %d\n", g_port);
    printf("  Protocol: %s\n", g_protocol == PROTO_TCP ? "TCP" : "UDP");
    printf("\n");
    
    /* Run client */
    if (g_protocol == PROTO_TCP)
    {
        run_tcp_client();
    }
    else
    {
        run_udp_client();
    }
    
    printf("Client stopped.\n");
    return 0;
}

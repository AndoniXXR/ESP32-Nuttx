#include <nuttx/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

#define BUFFER_SIZE 128

static volatile bool g_running = true;
static int g_port = 3000;
static bool g_use_tcp = true;  /* Default to TCP */

/* Convertir IP de network byte order a string manualmente (sin inet_ntop) */
static void ip_to_string(uint32_t ip, char *buf)
{
    unsigned char *bytes = (unsigned char *)&ip;
    char tmp[4];
    int pos = 0;
    
    for (int i = 0; i < 4; i++)
    {
        unsigned char byte = bytes[i];
        int len = 0;
        
        if (byte == 0)
        {
            tmp[0] = '0';
            len = 1;
        }
        else
        {
            int j = 0;
            unsigned char b = byte;
            while (b > 0)
            {
                tmp[j++] = '0' + (b % 10);
                b /= 10;
            }
            len = j;
            /* Invertir */
            for (int k = 0; k < len / 2; k++)
            {
                char t = tmp[k];
                tmp[k] = tmp[len - 1 - k];
                tmp[len - 1 - k] = t;
            }
        }
        
        for (int k = 0; k < len; k++)
        {
            buf[pos++] = tmp[k];
        }
        
        if (i < 3)
        {
            buf[pos++] = '.';
        }
    }
    buf[pos] = '\0';
}

/* Obtener timestamp simple sin strftime (solo contador de segundos) */
static unsigned long get_uptime_seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0)
    {
        return (unsigned long)ts.tv_sec;
    }
    return 0;
}

static int calculate(const char *expr, char *result, size_t result_size)
{
    long num1 = 0;
    long num2 = 0;
    char op = 0;
    int i = 0;
    int sign = 1;
    int idx = 0;
    char out[32];

    /* Saltar espacios iniciales */
    while (expr[i] == ' ' || expr[i] == '\t')
    {
        i++;
    }

    /* Primer número (solo enteros pequeños, sin overflow checks) */
    if (expr[i] == '-')
    {
        sign = -1;
        i++;
    }
    while (expr[i] >= '0' && expr[i] <= '9')
    {
        num1 = num1 * 10 + (expr[i] - '0');
        i++;
    }
    num1 *= sign;

    /* Operador */
    while (expr[i] == ' ' || expr[i] == '\t')
    {
        i++;
    }
    op = expr[i];
    if (op != '+' && op != '-' && op != '*' && op != '/' && op != '%')
    {
        strcpy(result, "ERROR");
        return -1;
    }
    i++;

    /* Segundo número */
    sign = 1;
    while (expr[i] == ' ' || expr[i] == '\t')
    {
        i++;
    }
    if (expr[i] == '-')
    {
        sign = -1;
        i++;
    }
    while (expr[i] >= '0' && expr[i] <= '9')
    {
        num2 = num2 * 10 + (expr[i] - '0');
        i++;
    }
    num2 *= sign;

    /* Operación */
    long res = 0;
    if ((op == '/' || op == '%') && num2 == 0)
    {
        strcpy(result, "ERROR");
        return -1;
    }
    switch (op)
    {
        case '+': res = num1 + num2; break;
        case '-': res = num1 - num2; break;
        case '*': res = num1 * num2; break;
        case '/': res = num1 / num2; break;
        case '%': res = num1 % num2; break;
        default:
            strcpy(result, "ERROR");
            return -1;
    }

    /* Convertir resultado a string manualmente (sin snprintf) */
    if (res == 0)
    {
        out[0] = '0';
        out[1] = '\0';
    }
    else
    {
        int is_neg = 0;
        if (res < 0)
        {
            is_neg = 1;
            res = -res;
        }
        char tmp[32];
        int j = 0;
        while (res > 0 && j < 31)
        {
            tmp[j++] = (char)('0' + (res % 10));
            res /= 10;
        }
        if (is_neg && j < 31)
        {
            tmp[j++] = '-';
        }
        tmp[j] = '\0';
        /* invertir */
        int k = 0;
        while (j > 0)
        {
            out[k++] = tmp[--j];
        }
        out[k] = '\0';
    }

    /* Copiar al buffer de salida con límite */
    idx = 0;
    while (idx + 1 < (int)result_size && out[idx] != '\0')
    {
        result[idx] = out[idx];
        idx++;
    }
    result[idx] = '\0';
    return 0;
}

static void handle_tcp_client(int client_fd, struct sockaddr_in *client_addr)
{
    char buffer[BUFFER_SIZE];
    char result[BUFFER_SIZE];
    char client_ip[16];
    ssize_t n;
    unsigned long uptime;
    
    /* Convertir IP del cliente a string manualmente */
    ip_to_string(client_addr->sin_addr.s_addr, client_ip);
    
    printf("Client connected from ");
    printf(client_ip);
    printf("\n");
    fflush(stdout);
    
    while (g_running)
    {
        memset(buffer, 0, sizeof(buffer));
        n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        
        if (n <= 0) break;
        
        buffer[n] = '\0';
        
        char *newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        newline = strchr(buffer, '\r');
        if (newline) *newline = '\0';
        
        /* Obtener uptime en segundos */
        uptime = get_uptime_seconds();
        
        /* Formato: > IP client [uptime] TCP: operacion */
        printf("> ");
        printf(client_ip);
        printf(" client [uptime:");
        /* Imprimir uptime manualmente */
        char uptime_str[12];
        int idx = 0;
        unsigned long tmp = uptime;
        if (tmp == 0)
        {
            uptime_str[0] = '0';
            idx = 1;
        }
        else
        {
            char rev[12];
            int rev_idx = 0;
            while (tmp > 0)
            {
                rev[rev_idx++] = '0' + (tmp % 10);
                tmp /= 10;
            }
            for (int i = rev_idx - 1; i >= 0; i--)
            {
                uptime_str[idx++] = rev[i];
            }
        }
        uptime_str[idx] = '\0';
        printf(uptime_str);
        printf("s] TCP: ");
        
        /* Imprimir operación carácter por carácter */
        for (int j = 0; buffer[j] != '\0' && j < 50; j++)
        {
            putchar(buffer[j]);
        }
        printf("\n");
        fflush(stdout);
		
        if (strcmp(buffer, "EXIT") == 0)
        {
            strcpy(result, "EXIT");
            send(client_fd, result, strlen(result), 0);
            printf("Client requested EXIT\n");
            fflush(stdout);
            g_running = false;
            break;
        }
        
        calculate(buffer, result, sizeof(result));
        
        /* Formato: < 10.0.0.2 server [uptime:XXXs] TCP: resultado */
        printf("< 10.0.0.2 server [uptime:");
        /* Imprimir uptime manualmente */
        char uptime_str2[12];
        int idx2 = 0;
        unsigned long tmp2 = uptime;
        if (tmp2 == 0)
        {
            uptime_str2[0] = '0';
            idx2 = 1;
        }
        else
        {
            char rev2[12];
            int rev_idx2 = 0;
            while (tmp2 > 0)
            {
                rev2[rev_idx2++] = '0' + (tmp2 % 10);
                tmp2 /= 10;
            }
            for (int i = rev_idx2 - 1; i >= 0; i--)
            {
                uptime_str2[idx2++] = rev2[i];
            }
        }
        uptime_str2[idx2] = '\0';
        printf(uptime_str2);
        printf("s] TCP: ");
        
        /* Imprimir resultado carácter por carácter */
        for (int j = 0; result[j] != '\0' && j < 50; j++)
        {
            putchar(result[j]);
        }
        printf("\n");
        fflush(stdout);
        
        send(client_fd, result, strlen(result), 0);
    }
    
    close(client_fd);
}

static int run_tcp_server(void)
{
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    int opt = 1;
    
    printf("TCP Server on port %d\n", g_port);
    fflush(stdout);
    
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) return -1;
    
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(g_port);
    
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        close(server_fd);
        return -1;
    }
    
    if (listen(server_fd, 5) < 0)
    {
        close(server_fd);
        return -1;
    }
    
    printf("Listening...\n");
    fflush(stdout);
    
    while (g_running)
    {
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) continue;
        handle_tcp_client(client_fd, &client_addr);
    }
    
    close(server_fd);
    return 0;
}

static int run_udp_server(void)
{
    int server_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];
    char result[BUFFER_SIZE];
    char client_ip[16];
    ssize_t n;
    unsigned long uptime;
    
    g_running = true;  /* Reset running flag */
    
    printf("UDP Server on port %d\n", g_port);
    fflush(stdout);
    
    server_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_fd < 0) return -1;
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(g_port);
    
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        close(server_fd);
        return -1;
    }
    
    printf("Listening...\n");
    fflush(stdout);
    
    while (g_running)
    {
        memset(buffer, 0, sizeof(buffer));
        n = recvfrom(server_fd, buffer, sizeof(buffer) - 1, 0,
                    (struct sockaddr *)&client_addr, &client_len);
        
        if (n <= 0) continue;
        
        buffer[n] = '\0';
        
        char *newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        newline = strchr(buffer, '\r');
        if (newline) *newline = '\0';
        
        /* Convertir IP del cliente */
        ip_to_string(client_addr.sin_addr.s_addr, client_ip);
        uptime = get_uptime_seconds();
        
        /* Log recepción */
        printf("> ");
        printf(client_ip);
        printf(" client [uptime:");
        char uptime_str[12];
        int idx = 0;
        unsigned long tmp = uptime;
        if (tmp == 0)
        {
            uptime_str[0] = '0';
            idx = 1;
        }
        else
        {
            char rev[12];
            int rev_idx = 0;
            while (tmp > 0)
            {
                rev[rev_idx++] = '0' + (tmp % 10);
                tmp /= 10;
            }
            for (int i = rev_idx - 1; i >= 0; i--)
            {
                uptime_str[idx++] = rev[i];
            }
        }
        uptime_str[idx] = '\0';
        printf(uptime_str);
        printf("s] UDP: ");
        for (int j = 0; buffer[j] != '\0' && j < 50; j++)
        {
            putchar(buffer[j]);
        }
        printf("\n");
        fflush(stdout);
        
        if (strcmp(buffer, "EXIT") == 0)
        {
            strcpy(result, "EXIT");
            sendto(server_fd, result, strlen(result), 0,
                  (struct sockaddr *)&client_addr, client_len);
            printf("Client requested EXIT\n");
            fflush(stdout);
            g_running = false;
            break;
        }
        
        calculate(buffer, result, sizeof(result));
        
        /* Log envío */
        printf("< 10.0.0.2 server [uptime:");
        char uptime_str2[12];
        int idx2 = 0;
        unsigned long tmp2 = uptime;
        if (tmp2 == 0)
        {
            uptime_str2[0] = '0';
            idx2 = 1;
        }
        else
        {
            char rev2[12];
            int rev_idx2 = 0;
            while (tmp2 > 0)
            {
                rev2[rev_idx2++] = '0' + (tmp2 % 10);
                tmp2 /= 10;
            }
            for (int i = rev_idx2 - 1; i >= 0; i--)
            {
                uptime_str2[idx2++] = rev2[i];
            }
        }
        uptime_str2[idx2] = '\0';
        printf(uptime_str2);
        printf("s] UDP: ");
        for (int j = 0; result[j] != '\0' && j < 50; j++)
        {
            putchar(result[j]);
        }
        printf("\n");
        fflush(stdout);
        
        sendto(server_fd, result, strlen(result), 0,
              (struct sockaddr *)&client_addr, client_len);
    }
    
    close(server_fd);
    return 0;
}

int main(int argc, FAR char *argv[])
{
    printf("Calculator Server\n");
    fflush(stdout);
    
    /* Parse arguments in format: protocol TCP port 3001 */
    for (int i = 1; i < argc - 1; i += 2)
    {
        if (strcmp(argv[i], "port") == 0)
        {
            g_port = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "protocol") == 0)
        {
            if (strcmp(argv[i + 1], "TCP") == 0 || strcmp(argv[i + 1], "tcp") == 0)
            {
                g_use_tcp = true;
            }
            else if (strcmp(argv[i + 1], "UDP") == 0 || strcmp(argv[i + 1], "udp") == 0)
            {
                g_use_tcp = false;
            }
        }
    }
    
    printf("Protocol: %s\n", g_use_tcp ? "TCP" : "UDP");
    printf("Port: %d\n", g_port);
    fflush(stdout);
    
    if (g_use_tcp)
    {
        return run_tcp_server();
    }
    else
    {
        return run_udp_server();
    }
}

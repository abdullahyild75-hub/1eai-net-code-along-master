// gcc 8_TCP_server.c -lws2_32 -o 8_TCP_server.exe
#define _WIN32_WINNT 0x0601

#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PORT 24042
#define MAX_NUMBER 1000000
#define MAX_CLIENTS (FD_SETSIZE - 1) /* 1 plaats voor de luistersocket */

struct Client
{
    SOCKET socket;
    long secret;
    char buffer[4];
    int received;
};

static SOCKET create_listen_socket(void)
{
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
        return INVALID_SOCKET;

    struct sockaddr_in address;
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *)&address, sizeof address) == SOCKET_ERROR ||
        listen(sock, SOMAXCONN) == SOCKET_ERROR)
    {
        closesocket(sock);
        return INVALID_SOCKET;
    }
    return sock;
}

/* rand() gaat op Windows maar tot 32767, dus combineren we twee waarden. */
static long random_secret(void)
{
    unsigned long value = ((unsigned long)(rand() & 0x7FFF) << 15) | (rand() & 0x7FFF);
    return (long)(value % (MAX_NUMBER + 1));
}

static void accept_client(SOCKET listen_socket, struct Client *clients, int *count)
{
    SOCKET sock = accept(listen_socket, NULL, NULL);
    if (sock == INVALID_SOCKET)
        return;

    if (*count >= MAX_CLIENTS)
    {
        closesocket(sock);
        return;
    }

    struct Client *client = &clients[(*count)++];
    client->socket = sock;
    client->secret = random_secret();
    client->received = 0;
    printf("Nieuwe speler, geheim getal: %ld\n", client->secret);
}

/* Geeft 0 terug als deze verbinding gesloten moet worden. */
static int handle_client(struct Client *client)
{
    int received = recv(client->socket, client->buffer + client->received,
                        (int)sizeof client->buffer - client->received, 0);
    if (received <= 0)
        return 0;

    client->received += received;
    if (client->received < (int)sizeof client->buffer)
        return 1; /* nog niet alle 4 bytes binnen */

    uint32_t network_guess;
    memcpy(&network_guess, client->buffer, sizeof network_guess);
    long guess = (long)(int32_t)ntohl(network_guess);
    client->received = 0;

    const char *answer = guess < client->secret ? "Hoger"
                       : guess > client->secret ? "Lager"
                       : "Correct";

    if (send(client->socket, answer, (int)strlen(answer), 0) == SOCKET_ERROR)
        return 0;

    return guess != client->secret;
}

static void close_client(struct Client *clients, int *count, int index)
{
    shutdown(clients[index].socket, SD_SEND);
    closesocket(clients[index].socket);
    clients[index] = clients[--(*count)];
    printf("Speler weg.\n");
}

static void run_server(SOCKET listen_socket)
{
    struct Client clients[MAX_CLIENTS];
    int count = 0;

    for (;;)
    {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(listen_socket, &readfds);
        for (int i = 0; i < count; i++)
            FD_SET(clients[i].socket, &readfds);

        if (select(0, &readfds, NULL, NULL, NULL) == SOCKET_ERROR)
        {
            printf("select error: %d\n", WSAGetLastError());
            break;
        }

        /* Achteruit, zodat verwijderen geen speler overslaat. */
        for (int i = count - 1; i >= 0; i--)
        {
            if (FD_ISSET(clients[i].socket, &readfds) && !handle_client(&clients[i]))
                close_client(clients, &count, i);
        }

        if (FD_ISSET(listen_socket, &readfds))
            accept_client(listen_socket, clients, &count);
    }

    while (count > 0)
        close_client(clients, &count, 0);
}

int main(void)
{
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
        return 1;

    SOCKET listen_socket = create_listen_socket();
    if (listen_socket == INVALID_SOCKET)
    {
        printf("Socket/bind error: %d\n", WSAGetLastError());
        WSACleanup();
        return 2;
    }

    srand((unsigned int)time(NULL));
    printf("TCP-server op poort %d (Ctrl+C = stoppen)\n", PORT);
    run_server(listen_socket);

    closesocket(listen_socket);
    WSACleanup();
    return 0;
}

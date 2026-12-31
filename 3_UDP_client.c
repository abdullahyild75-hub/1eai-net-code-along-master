// gcc 3_UDP_client.c -lws2_32 -o 3_UDP_client.exe
#define _WIN32_WINNT 0x0601

#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PORT "24042"
#define REPLY_TIMEOUT 16
#define FINAL_TIMEOUT 18 /* iets langer dan de 16 s van de server */

/* Maakt de socket en zoekt het serveradres op. */
static SOCKET create_socket(const char *host, struct sockaddr_in *server)
{
    struct addrinfo hints, *result;

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    if (getaddrinfo(host, PORT, &hints, &result) != 0)
        return INVALID_SOCKET;

    SOCKET sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    memcpy(server, result->ai_addr, sizeof *server);
    freeaddrinfo(result);
    return sock;
}

/* Geeft 0 terug als de speler wil stoppen. */
static int read_guess(char *text, int size)
{
    for (;;)
    {
        printf("\nGok een getal van 0 tot 99 (q = stoppen): ");
        fflush(stdout);

        if (fgets(text, size, stdin) == NULL || text[0] == 'q')
            return 0;

        char *end;
        long value = strtol(text, &end, 10);

        if (end != text && (*end == '\n' || *end == '\0') && value >= 0 && value <= 99)
        {
            text[strcspn(text, "\r\n")] = '\0';
            return 1;
        }
        printf("Ongeldig getal.\n");
    }
}

/* Wacht maximaal 'seconds' op een bericht. Geeft 1 terug als er iets kwam. */
static int receive_reply(SOCKET sock, int seconds, char *reply, int size)
{
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sock, &readfds);
    struct timeval timeout = {seconds, 0};

    if (select(0, &readfds, NULL, NULL, &timeout) <= 0)
        return 0;

    int received = recvfrom(sock, reply, size - 1, 0, NULL, NULL);
    if (received < 0)
        return 0;

    reply[received] = '\0';
    return 1;
}

static void play_round(SOCKET sock, const struct sockaddr_in *server, const char *guess)
{
    char reply[100];

    if (sendto(sock, guess, (int)strlen(guess), 0,
               (const struct sockaddr *)server, sizeof *server) == SOCKET_ERROR)
    {
        printf("sendto error: %d\n", WSAGetLastError());
        return;
    }

    if (!receive_reply(sock, REPLY_TIMEOUT, reply, sizeof reply))
    {
        printf("You lost ?\n");
        return;
    }
    printf("%s\n", reply);

    if (strcmp(reply, "You won ?") == 0 &&
        receive_reply(sock, FINAL_TIMEOUT, reply, sizeof reply))
        printf("%s\n", reply);
}

int main(int argc, char *argv[])
{
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
        return 1;

    struct sockaddr_in server;
    SOCKET sock = create_socket(argc > 1 ? argv[1] : "127.0.0.1", &server);
    if (sock == INVALID_SOCKET)
    {
        printf("Socket maken mislukt.\n");
        WSACleanup();
        return 2;
    }

    char guess[32];
    while (read_guess(guess, sizeof guess))
        play_round(sock, &server, guess);

    closesocket(sock);
    WSACleanup();
    return 0;
}
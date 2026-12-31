
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>

#pragma comment(lib, "Ws2_32.lib")

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 24042

int main(void)
{
    WSADATA wsa;
    SOCKET sock;
    struct sockaddr_in server;
    uint32_t guess_network;
    char response[128];
    int received;
    unsigned int guess;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup mislukt.\n");
        return 1;
    }

    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (sock == INVALID_SOCKET) {
        printf("Socket aanmaken mislukt.\n");
        WSACleanup();
        return 1;
    }

    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &server.sin_addr);

    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) == SOCKET_ERROR) {
        printf("Kan niet verbinden met de TCP-server.\n");
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    printf("Verbonden met TCP-server!\n");
    printf("Raad het getal tussen 0 en 1000000.\n\n");

    while (1) {
        printf("Geef je gok: ");

        if (scanf("%u", &guess) != 1 || guess > 1000000) {
            printf("Ongeldige invoer. Geef een getal tussen 0 en 1000000.\n");

            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
            continue;
        }

        /* Zet het getal om naar netwerkbytevolgorde */
        guess_network = htonl((uint32_t)guess);

        /* Verstuur exact 4 bytes */
        const char *data = (const char *)&guess_network;
        int sent = 0;

        while (sent < sizeof(guess_network)) {
            int result = send(sock, data + sent,
                              sizeof(guess_network) - sent, 0);

            if (result == SOCKET_ERROR || result == 0) {
                printf("Verzenden mislukt.\n");
                goto cleanup;
            }

            sent += result;
        }

        /* Ontvang het antwoord */
        received = recv(sock, response, sizeof(response) - 1, 0);

        if (received <= 0) {
            printf("Server heeft de verbinding gesloten.\n");
            break;
        }

        response[received] = '\0';
        printf("Server: %s\n\n", response);

        if (strstr(response, "Correct") != NULL) {
            printf("Proficiat! Je hebt het getal geraden!\n");
            break;
        }
    }

cleanup:
    closesocket(sock);
    WSACleanup();

    printf("TCP-client afgesloten.\n");
    return 0;
}

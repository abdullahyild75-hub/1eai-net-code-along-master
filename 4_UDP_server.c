// gcc 4_UDP_server.c -lws2_32 -o 4_UDP_server.exe
#define _WIN32_WINNT 0x0601

#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PORT 24042
#define FIRST_TIMEOUT_MS 8000
#define LATE_TIMEOUT_MS 16000

struct Guess
{
    struct sockaddr_in address;
    int value;
};

static SOCKET create_server_socket(void)
{
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET)
        return INVALID_SOCKET;

    struct sockaddr_in address;
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *)&address, sizeof address) == SOCKET_ERROR)
    {
        closesocket(sock);
        return INVALID_SOCKET;
    }
    return sock;
}

/* timeout_ms < 0 betekent: blijven wachten. */
static int wait_for_data(SOCKET sock, long timeout_ms)
{
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sock, &readfds);

    struct timeval timeout = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};

    return select(0, &readfds, NULL, NULL, timeout_ms < 0 ? NULL : &timeout) > 0;
}

/* Leest een bericht. value wordt -1 als het geen geldig getal is. */
static int receive_guess(SOCKET sock, struct Guess *guess)
{
    char buffer[100];
    socklen_t length = sizeof guess->address;
    int received = recvfrom(sock, buffer, sizeof buffer - 1, 0,
                            (struct sockaddr *)&guess->address, &length);
    if (received < 0)
        return 0;
    buffer[received] = '\0';

    char *end;
    long value = strtol(buffer, &end, 10);
    int valid = end != buffer && strspn(end, " \r\n") == strlen(end) &&
                value >= 0 && value <= 99;

    guess->value = valid ? (int)value : -1;
    return 1;
}

static void send_text(SOCKET sock, const struct sockaddr_in *to, const char *text)
{
    sendto(sock, text, (int)strlen(text), 0, (const struct sockaddr *)to, sizeof *to);
}

static int same_client(const struct sockaddr_in *a, const struct sockaddr_in *b)
{
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

/* Verzamelt gokken en geeft de eerste dichtste gok terug. */
static struct Guess collect_guesses(SOCKET sock)
{
    struct Guess best, guess;

    do
    {
        wait_for_data(sock, -1);
    } while (!receive_guess(sock, &best) || best.value < 0);

    int secret = rand() % 100;
    long timeout_ms = FIRST_TIMEOUT_MS;
    printf("\nNieuwe ronde, geheim getal: %d\nGok: %d\n", secret, best.value);

    while (wait_for_data(sock, timeout_ms))
    {
        if (!receive_guess(sock, &guess) || guess.value < 0)
            continue;

        printf("Gok: %d\n", guess.value);
        if (abs(guess.value - secret) < abs(best.value - secret))
            best = guess;

        timeout_ms /= 2;
    }
    return best;
}

/* Nomineert de winnaar en antwoordt 16 s lang op late berichten. */
static void finish_round(SOCKET sock, const struct Guess *best)
{
    int disqualified = 0;
    DWORD start = GetTickCount();
    DWORD elapsed;

    send_text(sock, &best->address, "You won ?");

    while ((elapsed = GetTickCount() - start) < LATE_TIMEOUT_MS)
    {
        struct Guess late;

        if (!wait_for_data(sock, (long)(LATE_TIMEOUT_MS - elapsed)) ||
            !receive_guess(sock, &late))
            continue;

        send_text(sock, &late.address, "You lost !");
        if (same_client(&late.address, &best->address))
            disqualified = 1;
    }

    if (!disqualified)
        send_text(sock, &best->address, "You won !");
}

int main(void)
{
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
        return 1;

    SOCKET sock = create_server_socket();
    if (sock == INVALID_SOCKET)
    {
        printf("Socket/bind error: %d\n", WSAGetLastError());
        WSACleanup();
        return 2;
    }

    srand((unsigned int)time(NULL));
    printf("UDP-server op poort %d (Ctrl+C = stoppen)\n", PORT);

    for (;;)
    {
        struct Guess best = collect_guesses(sock);
        finish_round(sock, &best);
    }
}
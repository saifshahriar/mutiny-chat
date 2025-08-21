#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <ncurses.h>

#define PORT 1111
#define BUFFER_SIZE 1024
#define NAME_SIZE 32

int main() {
    int sock;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    char input[BUFFER_SIZE];
    char username[NAME_SIZE];
    char server_ip[32];
    fd_set read_fds;

    // Ask username
    printf("Enter your name: ");
    fgets(username, sizeof(username), stdin);
    username[strcspn(username, "\n")] = 0; // remove newline

    // Ask server LAN IP
    printf("Enter server IP: ");
    fgets(server_ip, sizeof(server_ip), stdin);
    server_ip[strcspn(server_ip, "\n")] = 0;

    // Connect to server
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); exit(EXIT_FAILURE); }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) <= 0) {
        perror("Invalid address"); exit(EXIT_FAILURE);
    }

    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect"); exit(EXIT_FAILURE);
    }

    // Send username
    send(sock, username, strlen(username), 0);

    // ncurses setup
    initscr();
    cbreak();
    noecho();
    curs_set(1);
    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    WINDOW *msg_win = newwin(rows-3, cols, 0, 0);
    WINDOW *input_win = newwin(3, cols, rows-3, 0);
    scrollok(msg_win, TRUE);
    box(input_win, 0, 0);
    wrefresh(msg_win);
    wrefresh(input_win);

    keypad(input_win, TRUE);
    nodelay(input_win, TRUE); // non-blocking input
    int pos = 0;
    memset(input, 0, sizeof(input));

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(sock, &read_fds);
        int max_fd = sock;

        struct timeval tv = {0, 50000}; // 50ms
        int activity = select(max_fd + 1, &read_fds, NULL, NULL, &tv);

        // Incoming messages
        if (FD_ISSET(sock, &read_fds)) {
            int valread = read(sock, buffer, sizeof(buffer)-1);
            if (valread <= 0) {
                wprintw(msg_win, "Server disconnected.\n");
                wrefresh(msg_win);
                break;
            }
            buffer[valread] = '\0';
            wprintw(msg_win, "%s", buffer);
            wrefresh(msg_win);
        }

        // Read user input character by character
        int ch = wgetch(input_win);
        if (ch != ERR) {
            if (ch == '\n') {
                input[pos] = '\0';
                if (pos > 0) {
                    strcat(input, "\n");
                    send(sock, input, strlen(input), 0);
                }
                pos = 0;
                memset(input, 0, sizeof(input));
            } else if (ch == KEY_BACKSPACE || ch == 127) {
                if (pos > 0) {
                    pos--;
                    input[pos] = '\0';
                }
            } else if (ch >= 32 && ch <= 126) { // printable
                input[pos++] = ch;
                input[pos] = '\0';
            }

            // redraw input box
            werase(input_win);
            box(input_win, 0, 0);
            mvwprintw(input_win, 1, 1, "> %s", input);
            wmove(input_win, 1, 3 + pos);
            wrefresh(input_win);
        }
    }

    endwin();
    close(sock);
    return 0;
}

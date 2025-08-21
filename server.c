#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PORT        1111
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

typedef struct {
	int  fd;
	char name[32];
} client_t;

client_t clients[MAX_CLIENTS] = {
	{ 0, "" }
};
int server_fd;

void close_all() {
	printf("\nShutting down server...\n");
	for (int i = 0; i < MAX_CLIENTS; i++)
		if (clients[i].fd > 0)
			close(clients[i].fd);
	close(server_fd);
	exit(0);
}

void handle_sigint(int sig) {
	(void)sig;   // unused
	close_all();
}

int main() {
	struct sockaddr_in address;
	char               buffer[BUFFER_SIZE];
	fd_set             read_fds;
	int                max_fd, activity, valread;

	signal(SIGINT, handle_sigint);

	// Create server socket
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) {
		perror("socket");
		exit(EXIT_FAILURE);
	}

	// Allow port reuse
	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	address.sin_family      = AF_INET;
	address.sin_addr.s_addr = INADDR_ANY;
	address.sin_port        = htons(PORT);

	if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
		perror("bind");
		exit(EXIT_FAILURE);
	}

	if (listen(server_fd, 5) < 0) {
		perror("listen");
		exit(EXIT_FAILURE);
	}

	printf("Server started on port %d\n", PORT);

	while (1) {
		FD_ZERO(&read_fds);
		FD_SET(server_fd, &read_fds);
		max_fd = server_fd;

		for (int i = 0; i < MAX_CLIENTS; i++) {
			if (clients[i].fd > 0) {
				FD_SET(clients[i].fd, &read_fds);
				if (clients[i].fd > max_fd)
					max_fd = clients[i].fd;
			}
		}

		activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
		if (activity < 0)
			continue;

		// New connection
		if (FD_ISSET(server_fd, &read_fds)) {
			int addrlen   = sizeof(address);
			int client_fd = accept(server_fd, (struct sockaddr*)&address,
			                       (socklen_t*)&addrlen);
			if (client_fd < 0) {
				perror("accept");
				continue;
			}

			// Receive username
			valread         = read(client_fd, buffer, sizeof(buffer) - 1);
			buffer[valread] = '\0';

			int added = 0;
			for (int i = 0; i < MAX_CLIENTS; i++) {
				if (clients[i].fd == 0) {
					clients[i].fd = client_fd;
					strncpy(clients[i].name, buffer,
					        sizeof(clients[i].name) - 1);
					added = 1;
					break;
				}
			}

			if (!added) {
				char* msg = "Server full!\n";
				send(client_fd, msg, strlen(msg), 0);
				close(client_fd);
			} else {
				printf("[new client] %s\n", buffer);
			}
		}

		// Check clients for messages
		for (int i = 0; i < MAX_CLIENTS; i++) {
			int fd = clients[i].fd;
			if (fd > 0 && FD_ISSET(fd, &read_fds)) {
				valread = read(fd, buffer, sizeof(buffer) - 1);
				if (valread <= 0) {
					// Client disconnected
					printf("[client disconnected] %s\n", clients[i].name);
					close(fd);
					clients[i].fd      = 0;
					clients[i].name[0] = '\0';
					continue;
				}

				buffer[valread] = '\0';

				// Add timestamp and username
				time_t    t  = time(NULL);
				struct tm tm = *localtime(&t);
				char      msg[BUFFER_SIZE + 64];
				snprintf(msg, sizeof(msg),
				         "[%04d-%02d-%02d %02d:%02d:%02d] %s: %s",
				         tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
				         tm.tm_hour, tm.tm_min, tm.tm_sec, clients[i].name,
				         buffer);

				// Broadcast to all clients
				for (int j = 0; j < MAX_CLIENTS; j++)
					if (clients[j].fd > 0)
						send(clients[j].fd, msg, strlen(msg), 0);
			}
		}
	}

	close_all();   // should never reach here
	return 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <time.h> // Used to print the date and time
#include <arpa/inet.h>  // Used to extract client IP address

char *recvMessage(int fd)
{
    char *msg;
    uint32_t netLen;
    int recvLen = recv(fd, &netLen, sizeof(netLen), 0);
    if (recvLen != sizeof(netLen)) {
        fprintf(stderr, "recv got invalid length value (got %d)\n", recvLen);
        exit(1);
    }
    int len = ntohl(netLen);
    msg = malloc(len + 1);
    if (recv(fd, msg, len, 0) != len) {
        fprintf(stderr, "recv got invalid length msg\n");
        exit(1);
    }
    msg[len] = '\0';

    return msg;
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		printf("Overseer must be called with port only.\n");
		return 0;
	}
	
	// Extract the port from the input
    int port = atoi(argv[1]);
    if (port == 0) {
		printf("Port must be an integer.\n");
		return 0;
	}
	
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket() failed");
        return 1;
    }
    int opt_enable = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt_enable, sizeof(opt_enable));
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &opt_enable, sizeof(opt_enable));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind() failed");
        return 1;
    }

    if (listen(fd, 10) == -1) { // 10 awaiting connections max
        perror("listen() failed");
        return 1;
    }

    struct sockaddr clientaddr;
    socklen_t clientaddr_len;

    int clientfd = accept(fd, &clientaddr, &clientaddr_len);
    if (clientfd == -1) {
        perror("accept() failed");
        return 1;
    }

    // Do stuff with socket
    char *input = recvMessage(clientfd);
    time_t t = time(NULL);
	struct tm tm = *localtime(&t);
	
	char *ip_addr = inet_ntoa(addr.sin_addr);
	printf("%d-%02d-%02d %02d:%02d:%02d - connection received from %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ip_addr);
	fflush(stdout);
    printf("\nreceived: %s\n", input);
    fflush(stdout);

    free(input);

    if (shutdown(clientfd, SHUT_RDWR) == -1) {
        perror("shutdown()");
        return 1;
    }

    close(clientfd);

    close(fd);
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>

// Instruction messages
#define STARTUP_MSG "Please enter a well-formed command or \"--help\"\n"
#define INSTRUCTIONS "Usage: controller <address> <port> {[-o output_file] [-log log_file] [-t seconds] <file> [arg...] | mem [pid] | memkill <percent>}\n"
#define HELP_CMD "--help"

// Input command variables
#define MAX_CMD_LEN 100
char raw_cmd[MAX_CMD_LEN];

// Send the data to overseer.c
void sendMessage(int fd, const char *msg)
{
    int len = strlen(msg);
    uint32_t netLen = htonl(len);
    send(fd, &netLen, sizeof(netLen), 0);
    if (send(fd, msg, len, 0) != len) {
        fprintf(stderr, "send did not send all data\n");
        exit(1);
    }
}

// Process a --help command or return 1 to signal a call to validate
int process_input(char *raw_cmd)
{
	// Determine if this is a help command
	if(raw_cmd[5] == 'p') {
		if (raw_cmd[0] == '-' && raw_cmd[1] == '-' && raw_cmd[2] == 'h' && raw_cmd[3] == 'e' && raw_cmd[4] == 'l') {
			return 0;
		}
	// Else is not a help command
	}
	return 1;
}
		

int main()
{
	printf(STARTUP_MSG);
	scanf("%s", &raw_cmd);
	if (process_input(raw_cmd) < 1) {
		printf(INSTRUCTIONS);
		exit(1);
	} else {
		printf("not a help command\n");
		// validate(raw_cmd);
		exit(1);
	}
	
	// Setup the connection
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket() failed");
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    if (inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1) {
        perror("inet_pton() failed");
        return 1;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(12345);

    // Establish the connection
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect() failed");
        return 1;
    }

    char *dataToSend = "123456";
    sendMessage(fd, dataToSend);
    sendMessage(fd, dataToSend);

    if (shutdown(fd, SHUT_RDWR) == -1) {
        perror("shutdown() failed");
        return 1;
    }

    close(fd);
}

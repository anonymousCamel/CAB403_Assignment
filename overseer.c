#define _GNU_SOURCE // Used by asprintf()
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <ctype.h>
#include <stdbool.h>

#include "shared_funcs.c" // Functions used by both programs

#include <time.h> // Used to print the date and time
#include <arpa/inet.h>  // Used to extract client IP address
#define MAX_WAITING_CONNECTIONS 10

// Include the linked list queue implementation
#include "queue.c"

/*
 Function to process a received message
*/
char *recv_msg(int fd)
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


/****
 * Creates a Socket then attempts to bind an IPv4 Address to it
 * 
 * arguments:
 *  outSocket: the integer that will hold the "file descriptor"/ID of the newly created Socket
 *  port: The port to listen on
 * 
*/
bool init(int *outSocket, int port)
{
    // Create socket
    *outSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if(*outSocket != -1)
    {
        // Socket created successfully

        // Allow the forcing of specified IP and Port to be used
        setsockopt(*outSocket, SOL_SOCKET, SO_REUSEADDR, true, 1);
        setsockopt(*outSocket, SOL_SOCKET, SO_REUSEPORT, true, 1);

        // Give socket IPv4 Address
        // a. Create IPv4 "definition"
        struct sockaddr_in addr = {0};

        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);

        // b. Assign to Socket by "binding"
        if (bind(*outSocket, (struct sockaddr *)&addr, sizeof(addr)) != -1) 
        {
            return true;
        }
        else perror("Could not bind IP to Socket: ");

    }
    else
    {
        // Server failed to create socket
        perror("Failed to create socket: ");
    }
    return false;
}

/*
 Entry point of the Overseer program
*/
int main(int argc, char **argv)
{	
	if (argc != 2) {
		printf("Overseer must be called with port only.\n");
		return 0;
	} else {
		if (is_num(argv[1]) == 0) {
			printf("Port must be numerical only.\n");
			return 0;
		}
	}
	
	// Extract the port from the input
    int port = atoi(argv[1]);
    if (port == 0) {
		printf("Port must be an integer.\n");
		return 0;
	}
	
    int serverSocket; // The ID of the Socket

    // Set up the Socket
    if(init(&serverSocket, port))
    {
        // Everything went well and we have a socket that has an IP and port assigned to it

        // Time to listen to the socket and accept any incoming connections
        if(listen(serverSocket, MAX_WAITING_CONNECTIONS) != -1)
        {
            struct sockaddr_in clientaddr;
            socklen_t clientaddr_len;
            
            bool runServer = true;
            int clientSocket; // The socket ID of the last client communicated with
            
            while(runServer)
            {
                clientSocket = accept(serverSocket, &clientaddr, &clientaddr_len);
                if (clientSocket != -1) 
                {
                    // Receive the message from client
                    char *input = recv_msg(clientSocket);

                    // Log connection to console
                    time_t t = time(NULL);
                    struct tm tm = *localtime(&t);
                    char *ip_addr = inet_ntoa(clientaddr.sin_addr);
                    fprintf(stdout, "%d-%02d-%02d %02d:%02d:%02d - connection received from %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ip_addr);
                    // fflush(stdout);
                   
                    // Begin queue business...
                   
                    // Add job to queue 
                    queue(input);

                    // Remove job from queue
                    char *display;
                    asprintf(&display, dequeue());
                    printf("%s was dequeued\n", display);
                    free(display);
                    
                    // Free the memory allocated for message
                    free(input);

                }
                else
                {
                    // Could not create new socket for client
                    perror("Could not accept incoming connection");
                }
            }

            // Close the socket and tidy up
            close(clientSocket);
            close(serverSocket);
        }
        else
        {
            // Couldn't listen to the socket for some reason
            perror("Could not listen to port: ");
        }
    }
    else
    {
        // Could not create socket or was unable to bind IP to socket or both!
        return 1;
    }

    
    // // // Acknowledge receipt of message
    // time_t t = time(NULL);
	// struct tm tm = *localtime(&t);
	// char *ip_addr = inet_ntoa(addr.sin_addr);
	// fprintf(stdout, "%d-%02d-%02d %02d:%02d:%02d - connection received from %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ip_addr);
	// // fflush(stdout);

	// // Add the job to the queue
	// queue(input);
	
	// // For observation only:
    // fprintf(stdout, "\nreceived: %s\n", input);
    // // fflush(stdout);
    
    // // Dequeue the job for observation
    // char *display;
	// asprintf(&display, dequeue());
	// printf("%s was dequeued\n", display);
	// fflush(stdout);
	// free(display);
	
    // free(input);
}

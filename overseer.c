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

#include <sys/shm.h>
#include <sys/wait.h>

#include<stdarg.h>

#include "shared_funcs.c" // Functions used by both programs

#include <time.h> // Used to print the date and time
#include <arpa/inet.h>  // Used to extract client IP address
#define MAX_WAITING_CONNECTIONS 10


#define DEBUG


// Include the linked list queue implementation
#include "queue.c"

/*
 Function to process a received message
*/
char *recv_msg(int fd)
{

    // THIS IMPLEMENTATION NEEDS TO BE TESTED
    // FOR DATA LENGTH GREATER THAN 1 KB!

    char *buffer = malloc(1000);
    bool filled = false;
    int received = 0;
    int totalBytes = 0;

    char tempBuffer[1000] = {'\0'};

    while((received = recv(fd, &tempBuffer, sizeof(tempBuffer) - 2, 0)) > 0)
    {
        totalBytes += received;

        tempBuffer[totalBytes + 1] = '\0';

        // If the incoming request is larger than our buffer
        // resize the buffer to accomidate the larger request
        if(totalBytes > sizeof(tempBuffer) - 2)
        {
            buffer = realloc(buffer, totalBytes + received + 1);

            if(buffer == NULL)
            {
                perror("Could not allocate enough memory for message");
                
                return NULL;
            }
        }
        strcat(buffer, tempBuffer);
    }


    return buffer;
    

    // char *msg;
    // uint32_t netLen;
    // int recvLen = recv(fd, &netLen, sizeof(netLen), 0);
    // if (recvLen != sizeof(netLen)) {
    //     // fprintf(stderr, "recv got invalid length value (got %d)\n", recvLen);
    //     // exit(1);
    // }
    // int len = ntohl(netLen);
    // msg = malloc(len + 1);
    // if (recv(fd, msg, len, 0) != len) {
    //     // fprintf(stderr, "recv got invalid length msg\n");
    //     // exit(1);
    // }
    // msg[len] = '\0';

    // return msg;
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


// Modified from: https://stackoverflow.com/questions/11564187/modifying-printf
void lprintf(const char *format, ...)
{

    char buffer[512] = "";  
    va_list args;


    va_start(args,format);
    vsnprintf(buffer, 512, format, args);
    va_end(args);   

    time_t t = time(NULL);
    struct tm tm = *localtime(&t);

    printf("%d-%02d-%02d %02d:%02d:%02d - %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, buffer);
}


/****
 * Executes a process
 * return: The Process ID
 * 
*/
int ExecuteProcess(const char *process, const char* argv, int* outVal)
{
    
    // bool createdProcessSuccess = false;

    // Create shared memory space that will be used
    // to store the boolean variable above
    // int shmID = shmget(IPC_PRIVATE, 1, SHM_R | SHM_W);

    ///
    /// THIS HAS BEEN POSSIBLY (TEMPORARILY?) CHANGED. INSTEAD, I JUST RETURN
    /// 234 FROM THE CHILD PROCESS TO SIGNIFY THAT IT FAILED TO RUN. THIS IS
    /// SIMPLER THAN CREATING A SHARED MEMORY REGION, BUT SHOULD CHECK WITH
    /// TUTOR.
    ///

    // if(shmID > 0)
    // {
        
    // }
    // else
    // {
    //     perror("Could not create shared memory region");
    // }
    
    // Create a new child process that will be "swapped" with
    // the target process
    pid_t childPID = fork();

    if(childPID != -1)
    {
        // Execute the process on the child process
        if(childPID == 0)
        {
            // Attempt to execute the process by swapping the forked process with the "image" of the target executable
            if(execv(process, argv) == -1)
            {        
                // Kill the child process with a special return value of 234
                exit(234);
            }
        }
        else
        {
            // Parent code
            int status;
            wait(&status);
            *outVal = status;

            if(WEXITSTATUS(status) == 234)
            {
                return -1;
            }
            else
            {
                // Return the ID of the newly created process to the parent process
                // if the process was able to successfully executed, else -1 will be
                // returned at the end of the function
                return childPID;
            }
            
        }
    }
    else
    {
        perror("Could not execute process: ");
    }

    return -1;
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
	
    // lprintf("Attempting to execute %s\n", "waw");
    // int retVal = 0;
    // pid_t pID = ExecuteProcess("waw", "123", &retVal);
    // if(pID != -1)
    // {
    //     lprintf("%s has been executed with pid %d\n", "test", pID);
    //     lprintf("%d has terminated with status code %d\n", pID, WEXITSTATUS(retVal));
    // }
    // else
    // {
    //     lprintf("could not execute %s %s\n", "waw", 123);
    // }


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
            int c = sizeof(struct sockaddr_in);
            while(runServer)
            {
                clientSocket = accept(serverSocket, (struct sockaddr*)&clientaddr, (socklen_t *)&c);
                if (clientSocket != -1) 
                {
                    // Log connection to console
                    char *ip_addr = inet_ntoa(clientaddr.sin_addr);
                    lprintf("connection received from %s %d", ip_addr, ntohs(clientaddr.sin_port));

                    // Receive the message from client
                    char *input = recv_msg(clientSocket);
#ifdef DEBUG
                    printf("len: %d\n", strlen(input));
#endif
                    if(strlen(input) > 0)
                    {                    
                        // Begin queue business...
                    
                        // Add job to queue 
                        queue(input);

                        // Remove job from queue
                        // char *display;
                        // asprintf(&display, dequeue());
                        // lprintf("%s was dequeued", display);
                        // free(display);
                    }       
                    else
                    {
                        lprintf("empty request was provided");
                    }

                    lprintf("Closing connection with %s %d", ip_addr, ntohs(clientaddr.sin_port));
                    close(clientSocket);
                                 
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
}
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <string.h>
#include <ctype.h>


#define USAGE_STRING "Usage: controller <address> <port> {[-o out_file] [-log log_file] [-t seconds] <file> [arg...] | mem [pid] | memkill <percent>}\n"

#define DEBUG

enum RequestType
{
	EXECUTE,
	MEM,
	MEMKILL
};
typedef enum RequestType RequestType;

struct Request
{
	RequestType type;
	char *body;
	int size;
};
typedef struct Request Request;


/***
 * Creates a Request
 * 
*/
char* FormatRequest(RequestType type, char *body, int size)
{
	return NULL;
}

/*
 Function to process a received message
*/
char *recv_msg(int fd)
{
    const int maxAlloc = 1000;

    char *buffer = calloc(sizeof(char), maxAlloc);

    if(buffer != NULL)
    {
        int received = 0;
        int totalBytes = 0;

        char *tempBuffer = calloc(sizeof(char), maxAlloc);

        if(tempBuffer != NULL)
        {
            while((received = recv(fd, tempBuffer, maxAlloc - 1, 0)) > 0)
            {
                // If the incoming request is larger than our buffer
                // resize the buffer to accomidate the larger request
                if(received < totalBytes + received)
                {
                    buffer = realloc(buffer, totalBytes + received + 1);

                    if(buffer == NULL)
                    {
                        perror("Could not allocate enough memory for message");
                        free(tempBuffer);
                        return NULL;
                    }
                }

                strcat(buffer, tempBuffer);

                totalBytes += received;

                // Empty temp buffer for next round
                tempBuffer = memset(tempBuffer, 0, maxAlloc);
            }
            free(tempBuffer);
        }
    }
    else
    {
        perror("Unable to allocate memory to receive message");
        return "";
    }

    return buffer;
}


/**
 * Checks to make sure that all arguments for File command are in the right order
 * request: the request string to be sent over to overseer
 * 
 * returns: true/false whether or not the request is valid
*/
bool checkFileArgs(char *request)
{

	bool hasOFlag = false;
    bool hasLogFlag = false;
    bool hasTFlag = false;

    char *outFileName = NULL; // The name of the output file for the -o flag
    char *logFileName = NULL; // The name of the log file for the -log flag
    int expiryTime = 0; // The max amount of seconds a process can run for 

    char *posTemp = NULL; // Used to temporarily hold the starting index of the flag
    // Handle -o flag
    if((posTemp = strstr(request, "-o")) != NULL)
    {
        // Allocate enough space for the file name, based on FILENAME_MAX,
        // src: https://www.gnu.org/software/libc/manual/html_node/Limits-for-Files.html
        outFileName = calloc(FILENAME_MAX, sizeof(char));

        if(sscanf(posTemp, "-o %s", outFileName) != 1)
        {
			free(outFileName);
            return false;
        }
   
		hasOFlag = true;

		free(outFileName);
    }
    // Handle -log flag
	char *logPosTemp = NULL;
    if((logPosTemp = strstr(request, "-log")) != NULL)
    {
        logFileName = calloc(FILENAME_MAX, sizeof(char));

        if(sscanf(logPosTemp, "-log %s", logFileName) != 1)
        {
			free(logFileName);
            return false;
        }

		hasLogFlag = true;

		free(logFileName);
    }
    // Handle -t flag
	char *timePosTemp = NULL;
    if((timePosTemp = strstr(request, "-t")) != NULL)
    {
        if(sscanf(timePosTemp, "-t %d", &expiryTime) != 1)
        {
            return false;
        }
		hasTFlag = true;
    }

	// Check that they're in the right order
	if(hasTFlag && hasOFlag && hasLogFlag)
	{
		if(!(posTemp < logPosTemp && logPosTemp < timePosTemp))
		{
			return false;
		}
	}
	else if(hasTFlag)
	{
		if(hasLogFlag && timePosTemp < logPosTemp )
		{
			return false;
		}
		else if(hasOFlag && timePosTemp < posTemp)
		{
			return false;
		}
	}
	else if(hasLogFlag)
	{
		if(hasTFlag && logPosTemp < timePosTemp )
		{
			return false;
		}
		else if(hasOFlag && logPosTemp < posTemp)
		{
			return false;
		}
	}
	

	return true;
}

// Function forward declarations
int validate_ip(char *ip);
int validate_number(char *str);

int main(int argc, char **argv)
{
	int requestSize; // Size of request in bytes
	char *request; // The actual request to be sent to server/overseer

	if((argc >= 3 && !strcmp(argv[1], "--help")) || argc < 3)
	{
		bad_usage:
		printf(USAGE_STRING);
	}
	else
	{

		//argv[0] = controller
		//argv[1] = ip
		//argv[2] = port

		// Convert port from ascii to int
		int port = atoi(argv[2]);

		bool expectsReportBack = false;

		// Check if provided IP and Port are valid
		if(!strcmp(argv[1], "localhost")) strcpy(argv[1], "127.0.0.1");
		
		if(validate_ip(argv[1]) && port > 0 && port < 65535)
		{
			if(argv[3] != NULL && strlen(argv[3]) > 0)
			{
				// Check next set of arguments
				if(!strcmp(argv[3], "mem"))
				{
					// Handle mem
					if (argc == 4)
					{
						request = malloc(4); // "mem" + EOL sentinel
						strcat(request, "mem");
						requestSize = strlen(request);
						expectsReportBack = true;
					} 
					else if (argc == 5) 
					{
						int totalLength = 5 + strlen(argv[4]); // "mem" + space and EOL sentinel + <pid>
						request = malloc(totalLength);
						strcat(request, "mem ");
						strcat(request, argv[4]);
						requestSize = strlen(request);
						expectsReportBack = true;
					}
					else
					{
						goto bad_usage;
					}
				}
				else if(!strcmp(argv[3], "memkill"))
				{
					if (argc == 5)
					{
						float percent;
						percent = strtof(argv[4], NULL);
						if (percent > 100 || percent < 0)
							goto bad_usage;
							
						int totalLength = 9 + strlen(argv[4]); // "memkill" + space and EOL sentinel + <percent>
						request = malloc(totalLength);
						strcat(request, "memkill ");
						strcat(request, argv[4]);
						requestSize = strlen(request);
					}
					else 
					{
						goto bad_usage;
					}
				}
				else
				{
					// Handle file

					// Since an "infinite" number of arguments is allowed, we need to
					// find out the total length of the message to send. To do this,
					// we can just see how many arguments we have (argc), subtract
					// two, as they are the IP and Port, then the result is the number
					// of arguments passed through.

					int totalLength = 0;
					const int numArgs = argc - 3;

					// Get the length of each argument passed through
					// then add that to totalLength
					for(int i = 0; i < numArgs; i++)
					{
						totalLength += strlen(argv[3 + i]);
					}

					// accomdiate space for the white spaces after each argument, except the last one, 
					// hence the subtraction of 1
					totalLength += argc - 1; 

					// Allocate enough memory for the string containing the file and its arguments
					request = malloc(totalLength);

					// Copy all of the arguments to request
					for(int i = 0; i < numArgs; i++)
					{
						strcat(request, argv[3 + i]);

						// If this is not the last argument
						// add a white space after the argument
						if(i != numArgs - 1)
						{
							strcat(request, " ");
						}
					}
					requestSize = strlen(request);
					
					if(!checkFileArgs(request))
					{
						free(request);
						goto bad_usage;
					}
				}
				//
				// BEGIN NETWORKING STUFF
				//

				// Create our socket
				int mainSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

				if(mainSocket != -1)
				{
					// Fill in the server's info so that we can connect to it
					struct sockaddr_in overseerAddr = {0}; // might need to use memset, not sure
					overseerAddr.sin_port = htons(port);
					overseerAddr.sin_family = AF_INET;
					inet_aton(argv[1], &overseerAddr.sin_addr);

					// Conect the socket to the server/overseer
					if(connect(mainSocket, (struct sockaddr*)&overseerAddr, sizeof(struct sockaddr_in)) == 0)
					{
						// Connected successfully
						#ifdef DEBUG
						printf("Request: %s || Size: %d\n", request, requestSize);
						#endif
						// Send request over to server/overseer

						if(send(mainSocket, request, requestSize, 0) == requestSize)
						{
							// Sent successfully
							if(expectsReportBack)
							{
								// Receive the report back from Overseer
								char *report = NULL;
								report = recv_msg(mainSocket);

								if(report != NULL)
								{
									printf("%s\n", report);
								}
								else
								{
									printf("Could not receive report!");
								}
								
								free(report);
							}
						}
						else
						{
							perror("Could not send request to server or sent partial request");
						}
						
					}
					else
					{
						perror("Could not connect to server");
					}

					// End communication by closing socket
					close(mainSocket);
				}
				else
				{
					perror("Could not create socket");
				}

				// Tidy up
				free(request);
			}
			else
			{
				goto bad_usage;
			}
			
		}
		else
		{
			fprintf(stderr, "Provided IP or Port is invalid\n");
		}
	}
	return 0;
}


// Also used in IP validation by TutorialsPoint
int validate_number(char *str) {
   while (*str) {
      if(!isdigit(*str)){ // if the character is not a number, return false
         return 0;
      }
      str++; // point to next character
   }
   return 1;
}
int validate_ip(char *ip) { // check whether the IP is valid or not
   int num, dots = 0;
   char *ptr;
   if (ip == NULL) { return 0; }
   char copy[32];
   strcpy(copy, ip);
   ptr = strtok(copy, "."); // cut the string using dor delimiter
   if (ptr == NULL) { return 0; }
   while (ptr) {
	   // check whether the sub string is holding only number or not
      if (!validate_number(ptr)) { return 0; }
      num = atoi(ptr); // convert substring to number
      if (num >= 0 && num <= 255) {
            ptr = strtok(NULL, "."); //cut the next part of the string
            if (ptr != NULL) { dots++; } //increase the dot count
      } else { return 0; }
    }
    if (dots != 3) { return 0; } // if the number of dots are not 3, return false
    return 1; // must be valid IP addr
}

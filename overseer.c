#define _GNU_SOURCE // Used by asprintf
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

#include <fcntl.h> //open

#include <stdarg.h>

#include <time.h> // Used to print the date and time
#include <arpa/inet.h>  // Used to extract client IP address

#include <sys/file.h>

#define MAX_WAITING_CONNECTIONS 10

#define DEBUG


// Include the linked list queue implementation and POSIX threads
#include <pthread.h>
#define THREAD_POOL_SIZE 5
pthread_cond_t conditional = PTHREAD_COND_INITIALIZER; // Thread condition var
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; // Initialise the mutex
pthread_t threads[THREAD_POOL_SIZE];
bool terminateThreads = false;
#include "queue.h"

// Include the processes implementation
#include "process.h"
pthread_t terminationThread;
#define DEFAULT_TTL 10 // The maximum amount of time (seconds) a process is allowed to run for
int processCount = 0;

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
            while((received = recv(fd, tempBuffer, maxAlloc - 1, MSG_DONTWAIT)) > 0)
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
        int option = true;
        setsockopt(*outSocket, SOL_SOCKET, SO_REUSEADDR, &option, 1);
        setsockopt(*outSocket, SOL_SOCKET, SO_REUSEPORT, &option, 1);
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
// This is a bit of a hack, but essentially
// _lprintf had a previous implementation
// that did not allow to output to a specific file
// so, to avoid ugly code and having to change
// a bunch of things, I've instead just made this macro
// that allows the previous call to _lprintf to work just fine
// but now it also accepts a file name at the beginning.
#define lprintf(...) _lprintf(NULL, __VA_ARGS__)
// Modified from: https://stackoverflow.com/questions/11564187/modifying-printf
void _lprintf(char *filename, const char *format, ...)
{
    char buffer[512] = "";  
    va_list args;
    va_start(args,format);
    vsnprintf(buffer, 512, format, args);
    va_end(args);   
    
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    
    if(filename == NULL)
    {
        printf("%d-%02d-%02d %02d:%02d:%02d - %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, buffer);
    }
    else
    {
        FILE *file = fopen(filename, "a+");
        if(file)
        {
            fprintf(file, "%d-%02d-%02d %02d:%02d:%02d - %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, buffer);
            fflush(file);
            fclose(file);
        }
        else
        {
            #ifdef DEBUG
            perror("Could not open file ");
            #endif
        }   
    }
}

//
// Following to be moved into include files
//
typedef struct info_list info_t;
struct info_list {
	int numArgs;
    char *filename;
    char **args;
};

typedef struct process_list process_t;
struct process_list {     
    process_t *next;  
    pid_t pid;
    char current_time[20]; // YYYY-mm-dd HH:mm:ss
    int bytes_of_mem;
    info_t *info;
};

process_t *start;
process_t *end;

/*
 Check if we have already recorded the info for this pid
*/
info_t* GetExistingInfo(pid_t pid)
{
	process_t *process = start;
	while(process != NULL)
	{
		if(process->pid == pid)
		{
			if(process->info != NULL)
				return process->info;
		}
		process = process->next;
	}
	return NULL;
}

/*
 This function sets the data for a new process and once every second
 uses proc to retrieve the memory usage for a given process ID
*/
process_t* FetchInfo(pid_t pid, char *process, int numArgs, char **argv)
{   
    // Add data to the entry
    process_t *new = (process_t *) calloc(1, sizeof(process_t));
    
    if(new == NULL) {  
        perror("Failed to allocate space for new process in FetchInfo()\n");
        exit(0); 
    } else {
		new->pid = pid;
		
		// Get the current time
		time_t t = time(NULL);
		struct tm tm = *localtime(&t);
		sprintf(new->current_time, "%d-%02d-%02d %02d:%02d:%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
		
		// Fetch the memory usage for this pid
		char procFile[32];
        printf("PID: %d\n", pid);
		sprintf(procFile, "/proc/%d/maps", pid);

        printf("FILE: %s\n", procFile);
		
        char *line = NULL;
        size_t len = 0;
        ssize_t read;
        
        FILE *file = fopen(procFile, "r");

        if(file != NULL)
        {

            while ((read = getline(&line, &len, file)) != -1)
            {
                long long unsigned int min = 0, max = 0, offset = 0;
                int dev_major = 0, dev_minor = 0;
                long long unsigned int inode = -1;
                char perms[32];
                char test[100];

                int val = sscanf(line,"%Lx-%Lx %31s %Lx %x:%x %Lu %s\n", &min, &max, perms, &offset, &dev_major, &dev_minor, &inode, test);

                static  int count = 0;
                count++;
                // printf("[%d]: %s\n", count, line);

                if(val == 7)
                {   
                    if (inode == 0)
						new->bytes_of_mem += max - min;
                }
            }
            free(line);
            fclose(file);
        }
        
        // Store the filename and arguments once
        info_t *existingInfo = GetExistingInfo(pid);
        if(existingInfo == NULL)
        {
			info_t *info = (info_t *) calloc(1, sizeof(info_t));
			info->numArgs = numArgs;
			info->filename = process;
			info->args = malloc(numArgs * sizeof(char*));
			if(info->args == NULL)
			{
				perror("Failed to malloc new->args in FetchInfo()");
				exit(0);
			}
			
			if (numArgs != 0)
			{
				for (int i = 0; i < numArgs; i++)
				{
					info->args[i] = malloc(sizeof(char) * strlen(argv[i]));
					
					if(info->args[i] == NULL)
					{
						perror("Failed to malloc new->args[i] in FetchInfo()");
						exit(0);
					}
						
					strcpy(info->args[i], argv[i]);
				}
			}
			new->info = info;
		}
		else 
		{
			new->info = existingInfo;
		}
        
        // Set the next pointer
        new->next = NULL;         
	}
	// We don't want to include process with 0 memory usage (after a SIGTERM)
	if(new->bytes_of_mem == 0) {
		return NULL;
	} else {
		return new;
	}
}

/*
 This function adds a new process struct to the linked list
*/ 
void AppendToProcessList(process_t *new)
{
	// Avoid adding entries with 0 bytes of memory usage
	if (new != NULL) {
		pthread_mutex_lock(&lock);
		// If no items in linked list we add to front
		if(start == NULL) {
			start = new;
		// If there are items then add to the rear
		} else {
			end->next = new;
		}
		end = new;
		printf("ADDED TO LIST: %d <%s> %d Bytes, %f KB, %f MB\n", new->pid, new->current_time, new->bytes_of_mem, (float)new->bytes_of_mem / 1000, (float)new->bytes_of_mem / 1e6);
		pthread_mutex_unlock(&lock);
	}
}

/*
 Function to delete the linked list when terminating
*/
void CleanupProcessList()
{
	process_t *ptr = start;
	process_t *temp;
	while(ptr != NULL)
	{
		temp=ptr->next;
		free(ptr);
		ptr = temp;
	}
}

// END OF TO INCLUDE IN HEADER FILE ////


/*
 Remove a process from the history when it's terminated
*/
void RemoveFromList(pid_t pid)
{
    process_t *temp = start, *prev;
 
    // If start is the pid or multiple occurences in a row
    while (temp != NULL && temp->pid == pid) 
    {
        start = temp->next;
        free(temp); 
        temp = start;
    }
 
    // Delete occurrences other than head
    while (temp != NULL) 
    {
        // Search for the key to be deleted, keep track of
        // the previous node as we need to change
        while (temp != NULL && temp->pid != pid) 
        {
            prev = temp;
            temp = temp->next;
        }
 
        // If key was not present in linked list
        if (temp == NULL)
            return;
 
        // Unlink the node from linked list
        prev->next = temp->next;
 
        free(temp); // Free memory
 
        // Update Temp for next iteration of outer loop
        temp = prev->next;
    }
    processCount--;
}

/****
 * Executes a process
 * return: The Process ID
 * 
*/
int ExecuteProcess(const char *executionString, int* outVal, char *outFileName, char *logFileName, int maxTTL)
{
    
    // Extract process and argv from execution string
    // To do that, a quick and simple way could be to
    // ommit the first "word" in the string as that 
    // is the file to be executed. That means, anything
    // after the first word is just argv
    
    int lenOfTarget;// the length of the name of the file to be executed
    for(lenOfTarget = 0; lenOfTarget < strlen(executionString); lenOfTarget++)
    {
        // Once we reach the first space, break
        if(executionString[lenOfTarget] == ' ')
            break;
    }
    int len = strlen(executionString); // Length of the entire execution string
    char *process = calloc(lenOfTarget + 1, sizeof(char)); // the name of the file to be executed, +1 for null terminator
    strncpy(process, executionString, lenOfTarget);
    process[lenOfTarget + 1] = '\0';
    char **argv = NULL; // The arguments that were passed
    int numArgs = 0;
    // Make sure that there are arguments passed as well
    // if len - lenOfTarget == 0 then it means that no arguments
    // were passed
    if(len - lenOfTarget > 0)
    {
        // Start constructing argv
        // Allocate space for the first pointer/argument
        argv = calloc(1, sizeof(char*));
        // Loop through the execution string starting just after the target process
        int beginIndex = lenOfTarget + 1;
        int endIndex = 0;
        for(int i = beginIndex; i < len; i++)
        {
            // If we hit a white space or the end of the string
            if(executionString[i] == ' ' || i + 1 - len == 0)
            {
                numArgs++;
                // If we're at the very last character
                if(i + 1 - len == 0)
                {
                    // If we're at the very end of the arguemnt list, then
                    // we should not need to worry about spaces
                    endIndex = i;
                }
                else endIndex = i - 1;
                int strLen = (endIndex - beginIndex) + 2;
                // If we're not at the first argument
                if(beginIndex != lenOfTarget + 1)
                {
                    // Resize argv to accomidate the new argument
                    argv = realloc(argv, numArgs * sizeof(char*));
                    // Allocate space for the argument
                    argv[numArgs - 1] = calloc(strLen, sizeof(char));
                    // Place the argument into the newly allocated space
                    strncpy(argv[numArgs - 1], executionString + beginIndex, strLen);    
                    // argv[numArgs - 1][strLen - 1] = '\0';              
                }
                else
                {
                    // If we're at the very first argument, we can just make argv point to it
                    // as there is space already allocated
                    argv[0] = calloc(strLen, sizeof(char));
                    // Place string into new space
                    strncpy(argv[0], executionString + lenOfTarget + 1, strLen - 1);
                    // argv[0][strLen - 1] = '\0';
                }
                // If we're at the very last character
                if(i + 1 - len == 0)
                {
                    beginIndex = endIndex;   
                    // Set the very last index to NULL for execv
                    argv = realloc(argv, 1 + numArgs * sizeof(char*));
                    argv[numArgs] = NULL;
                }
                else beginIndex = endIndex + 2;
            }
        }
    }
    
    for(int i = 0; i < numArgs; i++)
    {
        lprintf("ARG[%d]: %s\n", i, argv[i]);
    }
    
    // Create a new child process that will be "swapped" with
    // the target process
    pid_t childPID = fork();
	
    if(childPID != -1)
    {
        // Execute the process on the child process
        if(childPID == 0)
        {
            // Handle -o flag if set
            if(outFileName != NULL && strlen(outFileName) > 0)
            {
                // Open file
                int file = open(outFileName, O_WRONLY | O_TRUNC | O_CREAT, S_IRUSR | S_IRGRP | S_IWGRP | S_IWUSR);
                if(file)
                {
                    // Redirect stderror and stdout to file
                    dup2(file, STDERR_FILENO);
                    dup2(file, STDOUT_FILENO);
                    close(file);
                }
                else
                {
                    #ifdef DEBUG
                    perror("Could not open file ");
                    #endif
                }
                
            }
            // Attempt to execute the process by swapping the forked process with the "image" of the target executable
            printf("PROCESS: %s\n", process);
            if(execv(process, argv) == -1)
            {        
                perror("execv ");
                // free process and argv in child process since execv failed
                free(process);
                for(int i = 0; i < numArgs; i++)
                    free(argv[i]);
                free(argv);
                // Kill the child process with a special return value of 234
                exit(234);
            }
        }
        else
        {
			// Count a new process
			processCount++;
			
            // Parent code
            int status;
            // Wait for the process to exit
            bool childActive;
            bool attemptedToKill = false;
            //bool addedToList = false;
            int secsPast = 0;

            do
            {
                childActive = !waitpid(childPID, &status, WNOHANG);
                // Check if TTL has elapsed
                if(secsPast >= maxTTL && !attemptedToKill)
                {                    
                   
                    lprintf("sent SIGTERM to %d", childPID);
                    kill(childPID, SIGTERM);
                    attemptedToKill = true;
                    secsPast = 0;
                }
                else if(secsPast >= 5 && attemptedToKill)
                {
                    lprintf("sent SIGKILL to %d", childPID);
                    kill(childPID, SIGKILL);
                    break;
                }
			
                sleep(1);
                secsPast++;

                // Track this new process
				AppendToProcessList(FetchInfo(childPID, process, numArgs, argv));

            } 
            while (childActive);
            
            // Remove the finished process
            RemoveFromList(childPID);
            
            *outVal = status;

            // free process and argv in parent
            free(process);
            for(int i = 0; i < numArgs; i++)
                free(argv[i]);
            free(argv);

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


void HandleFile(char *request)
{
    int status;

    // Check if the -o or -log flags are in the request

    bool hasOFlag = false;
    bool hasLogFlag = false;
    bool hasTFlag = false;

    char *outFileName = NULL; // The name of the output file for the -o flag
    char *logFileName = NULL; // The name of the log file for the -log flag
    int expiryTime = DEFAULT_TTL; // The max amount of seconds a process can run for 

    char *posTemp = NULL; // Used to temporarily hold the starting index of the flag
    // Handle -o flag
    if((posTemp = strstr(request, "-o")) != NULL)
    {
        // Allocate enough space for the file name, based on FILENAME_MAX,
        // src: https://www.gnu.org/software/libc/manual/html_node/Limits-for-Files.html
        outFileName = calloc(FILENAME_MAX, sizeof(char));

        if(sscanf(posTemp, "-o %s", outFileName) != 1)
        {
            lprintf("Error: Could not extract output file name");
        }
        else
        {
            hasOFlag = true;

            // Remove the -o flag and its argument from the request string
            int flagLen = strlen(outFileName) + strlen("-o ") + 1;
            // Remove the -o flag and filename from the request string
            request = memmove(request, posTemp + flagLen, strlen(request));
        }

        
        #ifdef DEBUG
        lprintf("SSCANF: %s", outFileName);
        #endif
    }
    // Handle -log flag
    if((posTemp = strstr(request, "-log")) != NULL)
    {

        logFileName = calloc(FILENAME_MAX, sizeof(char));

        if(sscanf(posTemp, "-log %s", logFileName) != 1)
        {
            lprintf("Error: Could not extract log file name");
        }
        else
        {
            hasLogFlag = true;
            int flagLen = strlen(logFileName) + strlen("-log ") + 1;

            // Remove the -log flag and its argument from the request string
            request = memmove(request, posTemp + flagLen, strlen(request));
        }

        #ifdef DEBUG
        lprintf("SSCANF: %s", logFileName);
        #endif
    }
    // Handle -t flag
    if((posTemp = strstr(request, "-t")) != NULL)
    {
        if(sscanf(posTemp, "-t %d", &expiryTime) != 1)
        {
            lprintf("Error: Could not extract expiry time, defaulting to %d seconds", DEFAULT_TTL);
        }
        else
        {
            hasTFlag = true;
            //src: https://stackoverflow.com/questions/3068397/finding-the-length-of-an-integer-in-c
            int flagLen = floor(log10(abs(expiryTime))) + 1 + strlen("-t ") + 1;

            // Remove the -t flag and its argument from the request string
            request = memmove(request, posTemp + flagLen, strlen(request));
        }
    }
    
    if(hasLogFlag)
        _lprintf(logFileName, "Attempting to execute %s", request);
    else
        lprintf("Attempting to execute %s", request);
    
    pid_t pID = ExecuteProcess(request, &status, (hasOFlag) ? outFileName : NULL, (hasLogFlag) ? logFileName : NULL, expiryTime);
    if(pID != -1)
    {
        if(hasLogFlag)
        {
            _lprintf(logFileName, "%s has been executed with pid %d", request, pID);
            _lprintf(logFileName, "%d has terminated with status code %d", pID, WEXITSTATUS(status));
        }
        else
        {
            lprintf("%s has been executed with pid %d", request, pID);
            lprintf("%d has terminated with status code %d", pID, WEXITSTATUS(status));
        }
    }
    else
    {
        if(hasLogFlag)
            _lprintf(logFileName, "could not execute %s\n", request);
        else
            lprintf("could not execute %s\n", request);
    }
    
    free(logFileName);
    free(outFileName);
}

// Numeric validation from https://rosettacode.org/wiki/Determine_if_a_string_is_numeric#C
int IsNumber(const char * s)
{
    if (s == NULL || *s == '\0' || isspace(*s))
        return 0;
    char * p;
    strtod (s, &p);
    return *p == '\0';
}

/* 
 Requested memory information using "mem <pid>" command
 Inspired by https://www.geeksforgeeks.org/print-reverse-of-a-linked-list-without-actually-reversing/
*/
char *processReportToSend;
void ProcessReport(int pid, process_t *process)
{ 
    if (process == NULL) 
       return; 
  
	// Use recursion to traverse in chronological order
    ProcessReport(pid, process->next); 
  
    // This will print front last and end first
    if (process->pid == pid)
    {
		char *row;
		asprintf(&row, "%s %d", process->current_time, process->bytes_of_mem);
		if (processReportToSend == NULL)
		{
			asprintf(&processReportToSend, "%s", row);
		}
		else
		{
			char *temp;
			asprintf(&temp, "%s\n%s", row, processReportToSend);
			asprintf(&processReportToSend, "%s", temp);
		}
	}
}

// Enum for UniqueTraverse()
enum TraverseType 
{
	MEM,
	MEMKILL
}TraverseType;

char *allProcessesReportToSend; // For "mem" type

// Variables for "memkill" type
struct sysinfo {
           long uptime;             /* Seconds since boot */
           unsigned long loads[3];  /* 1, 5, and 15 minute load averages */
           unsigned long totalram;  /* Total usable main memory size */
           unsigned long freeram;   /* Available memory size */
           unsigned long sharedram; /* Amount of shared memory */
           unsigned long bufferram; /* Memory used by buffers */
           unsigned long totalswap; /* Total swap space size */
           unsigned long freeswap;  /* swap space still available */
           unsigned short procs;    /* Number of current processes */
           unsigned long totalhigh; /* Total high memory size */
           unsigned long freehigh;  /* Available high memory size */
           unsigned int mem_unit;   /* Memory unit size in bytes */
           char _f[20-2*sizeof(long)-sizeof(int)]; /* Padding to 64 bytes */
       };
float percent;
unsigned long avail_mem;

/*
 This function serves the "mem" and "memkill" requests with a traversal of only unique pids
*/
void UniqueTraverse(enum TraverseType type)
{
	pid_t foundProcesses[processCount];
	memset(foundProcesses, '0', sizeof(foundProcesses)); // Must reset the found array
	int foundCount = 0;
    free(allProcessesReportToSend);
	allProcessesReportToSend = NULL; // Must reset the report string

	process_t *process = start;
	while(process != NULL)
	{
		pid_t foundPID = process->pid;
		bool seen = false;
		for (int i = 0; i < processCount; i++)
		{
			if (foundPID == foundProcesses[i])
			{
				seen = true;
			}
		}
		if (!seen)
		{
			foundProcesses[foundCount] = foundPID;
			foundCount++;
			switch(type){
				case MEM:
				{
					char *row;
					asprintf(&row, "%d %d %s", foundPID, process->bytes_of_mem, process->info->filename);
					if (process->info->numArgs != 0)
					{
						for (int i = 0; i < process->info->numArgs; i++)
						{	
							char *temp;
							asprintf(&temp, "%s %s", row, process->info->args[i]);
							asprintf(&row, "%s", temp);
						}
					}
					
					if (allProcessesReportToSend == NULL)
					{
						asprintf(&allProcessesReportToSend, "%s", row);
					}
					else
					{
						char *temp;
						asprintf(&temp, "%s\n%s", allProcessesReportToSend, row);
						asprintf(&allProcessesReportToSend, "%s", temp);
					}
					break;
				}
				case MEMKILL:
				{
					if(((process->bytes_of_mem / (float)avail_mem) * 100) >= percent)
					{
						kill(foundPID, SIGKILL);
						lprintf("sent SIGKILL to %d", foundPID);
					}
					break;
				}
				default:
				{
					perror("Reached default statement in UniqueTraverse()");
					break;
				}
			} // End of switch
		}
		
		process = process-> next;
		
	} // End of while loop
}



void HandleConnection(int socket)
{
    // Receive the message from client
    char *request = recv_msg(socket);

    if(strlen(request) > 0)
    {
        #ifdef DEBUG
        printf("len: %d\n", (int)strlen(request));
        #endif

        lprintf("Received: %s", request);

        // Since this an an unknown request coming in
        // we should check what sort of content is in it
        // i.e. what type of request did the controller send?
        char type[10];
        sprintf(type, "%.3s", request);
        if(!strcmp("mem", type))
        {
			// Request begins with "mem" but check if "memkill"
			sprintf(type, "%.7s", request);
			if(!strcmp("memkill", type))
			{
				// Handle memkill
				#ifdef DEBUG
				lprintf("Received MEMKILL request\n");
				#endif
				
				// Extract the percent from the request
				char *firstHalf = strtok(request, " ");
				char *percent_in = strtok(NULL, " ");
				// Extract the input percentage threshold
				percent = strtof(percent_in, NULL);
				
				// Extract the total usable main memory size
				struct sysinfo info;
				if (sysinfo(&info) < 0)
					perror("Failed to call sysinfo in HandleMemkill");
				avail_mem = info.totalram;
				
				// Check each pid in the linked list to determine their memory usage
				enum TraverseType type;
				type = MEMKILL;
				UniqueTraverse(type);
				
			} else { // Otherwise it must be a "mem" request
				#ifdef DEBUG
				lprintf("Received MEM request\n");
				#endif
				
				// Check if this a basic mem request
				if(strlen(request) == 3)
				{
					enum TraverseType type;
					type = MEM;
					UniqueTraverse(type);
					printf("start of report----\n%s\n----end of report\n", allProcessesReportToSend);
					fflush(stdout);
                    
                    if(allProcessesReportToSend != NULL)
                    {
                         // Send report to controller
                        send(socket, allProcessesReportToSend, strlen(allProcessesReportToSend), 0);
                    }
                    else
                    {
                        // Report is null so no report available
                        char msg[] = "No report available at this time";
                        send(socket, msg, strlen(msg), 0);
                    }
                    

				}
				else // Otherwise this mem request specifies a pid
				{
					// Extract the pid from the request
					char *firstHalf = strtok(request, " ");
					char *pid = strtok(NULL, " ");
					ProcessReport(atoi(pid), start);
					printf("start of report----\n%s\n-----end of report\n", processReportToSend);
					fflush(stdout);

                    if(processReportToSend != NULL)
                    {
                         // Send report to controller
                        send(socket, processReportToSend, strlen(processReportToSend), 0);
                    }
                    else
                    {
                        // Report is null so no report available
                        char msg[] = "No report available at this time";
                        send(socket, msg, strlen(msg), 0);
                    }


					// Must reset the report for next time
					processReportToSend = NULL;
                    free(processReportToSend);
				}
			}
        }
        else // Request does not begin with "mem"
        {
            // Handle file
            #ifdef DEBUG
            lprintf("Received FILE request\n");
            #endif

            HandleFile(request);
        }
    }  
    else
    {
        lprintf("empty request was provided");
    }

    // Free the memory allocated for request
    free(request);
}

/*
 Function threads will execute
*/
void HelperThreadsFunc(void *data)
{
	while (!terminateThreads) {

        pthread_mutex_lock(&lock);

        int clientSocket = 0;
        struct sockaddr_in clientaddr = {0};

        // If there are no jobs, just wait
        while((clientSocket = dequeue(&clientaddr)) == 0 && !terminateThreads)
            pthread_cond_wait(&conditional, &lock);


        // Process the job
        pthread_mutex_unlock(&lock); // Once request retrieved we can unlock

        if (clientSocket == 0 && !terminateThreads) 
        {
            printf("Received invalid client socket \n");
        }
        else if(!terminateThreads)
        {
           
            HandleConnection(clientSocket);

            char *ip_addr = inet_ntoa(clientaddr.sin_addr);
            lprintf("Closing connection with %s %d", ip_addr, ntohs(clientaddr.sin_port));

            close(clientSocket); 
        }
	} // End terminateThreads while loop
}

/*
 Create the helper threads
*/
void InitThreads()
{
	for (int i = 0; i < THREAD_POOL_SIZE; i++) {
		pthread_create(&threads[i], NULL, (void*)HelperThreadsFunc, NULL);
	}
}

/*
 Helper thread cleanup
*/
void CleanupThreads()
{
	terminateThreads = true;

    // Wake all threads up
    pthread_cond_broadcast(&conditional);

    // Wait for threads to finish before terminating
    for (int i = 0; i < THREAD_POOL_SIZE; i++) {
		pthread_join(threads[i], NULL);
	}
    // pthread_join(terminationThread, NULL);

	pthread_mutex_destroy(&lock);
}

#include <sys/time.h>
// void TerminationThreadFunction()
// {

//     while(!terminateThreads)
//     {

//         pthread_mutex_lock(&processListLock);
//         // Check if any process has expired
//         processNode *tempNode = processHead;
//         pthread_mutex_unlock(&processListLock);


//         // lprintf("BEFORE-THREAD");
//         struct timeval t1, t2;
//         double elapsedTime;

//         while(tempNode != NULL)
//         {

//             // start timer
//             gettimeofday(&t1, NULL);

//             if(process_expired(tempNode->process))
//             {
//                 pid_t pid = tempNode->process->processID;

//                 if(!tempNode->process->attemptedToKill)
//                     lprintf("sent SIGTERM to %d", pid);
//                 else
//                     lprintf("sent SIGKILL to %d", pid);

//                 process_terminate(tempNode->process);
               
//             }
//             else 
//             {
//                 // printf("ELSE CALLED\n");
//             }
//             tempNode = tempNode->next;

//             // stop timer
//             gettimeofday(&t2, NULL);

//             // compute and print the elapsed time in millisec
//             elapsedTime = (t2.tv_sec - t1.tv_sec) * 1000.0;      // sec to ms
//             elapsedTime += (t2.tv_usec - t1.tv_usec) / 1000.0;   // us to ms
//             // printf("%f ms.\n", elapsedTime);
//         }

//         // lprintf("AFTER-THREAD");


//         sleep(1);
//     }
// }

bool runServer = true;
int serverSocket; // The ID of the Socket

void handle_sigint(int sigint)
{
    // Clean up
    runServer = false;
    if(serverSocket != -1)
        shutdown(serverSocket, SHUT_RDWR);

    CleanupThreads();

    // kill all children
    kill(0, SIGKILL);

    exit(0);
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
		if (IsNumber(argv[1]) == 0) {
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
	
    // Handle SIGINT
    signal(SIGINT, handle_sigint); 

	// Create the thread pool
	InitThreads();

    // Set up the Socket
    if(init(&serverSocket, port))
    {

        // Init process list
        // process_list_init();

        // Create termination thread
        // pthread_create(&terminationThread, NULL, TerminationThreadFunction, NULL);

        // Everything went well and we have a socket that has an IP and port assigned to it
        // Time to listen to the socket and accept any incoming connections
        
        if(listen(serverSocket, MAX_WAITING_CONNECTIONS) != -1)
        {
            struct sockaddr_in clientaddr = {0};
            
            int clientSocket; // The socket ID of the last client communicated with
            int c = sizeof(clientaddr);
            while(runServer)
            {
                clientSocket = accept(serverSocket, (struct sockaddr*)&clientaddr, (socklen_t *)&c);	

                if (clientSocket != -1) 
                {
                    // Log connection to console
                    char *ip_addr = inet_ntoa(clientaddr.sin_addr);
                    lprintf("connection received from %s %d", ip_addr, ntohs(clientaddr.sin_port));

                    pthread_mutex_lock(&lock);
                    
                    // Add job to queue
                    enqueue(clientSocket, clientaddr);
                   
                    // Signal threads
                    pthread_cond_signal(&conditional);
                    
                    pthread_mutex_unlock(&lock);
                    
                    // Remove job from queue
                    // char *display;
                    // asprintf(&display, dequeue());
                    // lprintf("%s was dequeued", display);
                    // free(display);
                }
                else
                {
                    // Could not create new socket for client
                    perror("Could not accept incoming connection");
                }
            } // End of runserver while loop
            // Tidy up
            CleanupThreads(); // Wait for threads to complete before we terminate
            CleanupProcessList(); // Delete the process linked list
            // process_list_cleanup();
            close(serverSocket);
        }
        else
        {
            // Couldn't listen to the socket for some reason
            perror("Could not listen to port");
        }
    }
    else
    {
        // Could not create socket or was unable to bind IP to socket or both!
        perror("Could not create socket and/or unable to bind IP to socket");
    }
    
    return 1;
}

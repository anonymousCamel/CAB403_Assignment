#ifndef PROCESS_H
#define PROCESS_H

#include <time.h>
#include <sys/types.h>
#include <stdbool.h>
#include <signal.h>
#include <stdlib.h>
#include <pthread.h>
#include <math.h>
#include <stdio.h>
#include <sys/wait.h>

struct process
{
    int TTL; // Time to Live, e.g. the amount of seconds before termination
    pid_t processID; // The ID of the proccess
    time_t creationTimestamp; // The timestamp when the proccess was executed 
    bool attemptedToKill;
};
typedef struct process process;


process *process_create(pid_t proccessID, int TTL);
bool process_terminate(process *process);
int process_expired(process *process);

struct processNode
{
    process *process;
    pthread_mutex_t* mutexLock;
    struct processNode *next;

};
typedef struct processNode processNode;

processNode *processHead;
int processNumNodes;

pthread_mutex_t processListLock;

void process_list_cleanup();
void process_list_add(process *process);
void process_list_remove(pid_t processID);
void process_list_init();


#endif
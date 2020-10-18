#include "process.h"

process *process_create(pid_t proccessID, int TTL)
{
    process *tempProcess = malloc(sizeof(process));
    tempProcess->processID = proccessID;

    time_t currentTime;
    time(&currentTime);
    tempProcess->creationTimestamp = currentTime;

    tempProcess->attemptedToKill = false;
    tempProcess->TTL = TTL;

    return tempProcess;
}

int process_expired(process *process)
{
    if(process != NULL)
    {

        pthread_mutex_lock(&processListLock);

        time_t currentTime;

        time(&currentTime);

        int diff = round(difftime(currentTime, process->creationTimestamp));

        bool ret = (diff > process->TTL) ? true : false;

        printf("Checking if expired [%d]: %d \n", process->processID, ret);

        pthread_mutex_unlock(&processListLock);


        return ret;
        
    }

    return -1;
}

void process_list_remove(pid_t processID)
{
    if(processID != 0 && processHead != NULL)
    {

        printf("Removing node %d\n", processID);

        pthread_mutex_lock(&processListLock);

        // Remove the process from the list
        processNode *prev = NULL;
        processNode *temp = processHead;

        // Check if head contains the target process to be deleted
        if(temp != NULL && temp->process->processID == processID)
        {
            processNode *oldHead = processHead;
            processHead = processHead->next;

            free(oldHead->process);
            free(oldHead);
        }
        else
        {
            // Else loop through all of them and if the target is found
            // stitch together the before and after nodes
            while(temp != NULL && temp->process->processID != processID)
            {
                prev = temp;
                temp = temp->next;
            }

            if(temp != NULL)
            {
                prev->next = temp->next;

                free(temp->process);
                free(temp);
            }
        }

        processNumNodes--;

        printf("Num nodes %d\n", processNumNodes);

        pthread_mutex_unlock(&processListLock);
    }
}

void process_list_add(process *process)
{
    processNode *tempNode = malloc(sizeof(processNode));

    pthread_mutex_init(tempNode->mutexLock, NULL); 

    if(tempNode != NULL)
    {
        tempNode->process = process;
        pthread_mutex_lock(&processListLock);

        if(processHead != NULL)
        {
            processNode *temp = processHead;
            while(temp->next != NULL)
            {
                temp = temp->next;
            }
            temp->next = tempNode;
        }
        else
        {
            processHead = tempNode;
        }
        
        processNumNodes++;
        pthread_mutex_unlock(&processListLock);

    }
}

void process_list_init()
{
    processHead = NULL;
    processNumNodes = 0;
    pthread_mutex_init( &processListLock, NULL); 
}

void process_list_cleanup()
{
    if(processHead != NULL)
    {
        processNode *temp = NULL;
        while(processHead != NULL)
        { 
            temp = processHead;
            processHead = processHead->next;
            
            pthread_mutex_destroy(temp->mutexLock);
            free(temp->process);
            free(temp);
        }
    }
    pthread_mutex_destroy(&processListLock);
}

bool process_terminate(process *process)
{
    if(process != NULL)
    {
        // Attempt to kill the child proccess using SIGTERM if we haven't attempted to kill it before
        // else, use SIGKILL

        int retval = kill(process->processID, (process->attemptedToKill) ? SIGKILL : SIGTERM);

        int status;

        int waitret = waitpid(process->processID, &status, WNOHANG);
    
        if(retval == 0 && waitret != 0 && WIFEXITED(status))
        {
            // Child was killed successfully ( ͡° ͜ʖ ͡°)
            return true;
        }
        else
        {
            process->attemptedToKill = true;
            
            // Reset creation timestamp and set TTL to five seconds
            time_t currentTime;
            time(&currentTime);
            process->creationTimestamp = currentTime;
            process->TTL = 5;
        }
    }
    return false;
}
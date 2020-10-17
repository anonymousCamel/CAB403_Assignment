#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>

#include "queue.h"

// Append a new job the back of the queue
void enqueue(int socket, struct sockaddr_in clientaddr, socklen_t clientaddr_len)  
{  
	// Allocate space for the new element
	node_t *new = (node_t *) malloc (sizeof(node_t));  
	
  printf("ADDED TO QUEUE\n");

	// Check if successful
    if(new == NULL) {  
        perror("Failed to allocate space for new node.\n");
        exit(0); 
    } else {
		// strcpy(new->data, job); // Set the data for the new node
		
    new->socket = socket;
    new->clientaddr = clientaddr;
    new->clientaddr_len = clientaddr_len;
    
    new->next = NULL;
		// If no items in queue we add to front
		if(rear == NULL) {
			front = new;
		// If there are still items then add to the rear
		} else {
			rear->next = new;
		}
		rear = new;
    } 
}

// Return a job from the head of the queue and delete it
int dequeue(struct sockaddr_in *clientaddr, socklen_t *clientaddr_len)
{  
	  int socket = 0;
	  // If there are no elements we return NULL
    if(front != NULL) 
    {
		 node_t *ptr = front;
        
        socket = ptr->socket;

        *clientaddr = ptr->clientaddr;

        // memcpy(clientaddr, &ptr->clientaddr, sizeof(struct sockaddr_in));

        // clientaddr = ptr->clientaddr;
        *clientaddr_len = ptr->clientaddr_len;

        // asprintf(&job, (char*)ptr->data);
        front = front->next;
        // If there are no more elements set the rear to NULL
        if (front == NULL) { rear = NULL; }
        free(ptr);
    }

    return socket;
}        

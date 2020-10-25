#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>

#include "queue.h"

/****
 * Append a new job the back of the queue.
 * 
 * arguments:
 *    socket: The client socket we received from
 *    clientaddr: The client IP and port
 * 
*/
void Enqueue(int socket, struct sockaddr_in clientaddr)  
{  
	// Allocate space for the new element
	node_t *new = (node_t *) malloc (sizeof(node_t));  

	// Check if successful
    if(new == NULL) {  
        perror("Failed to allocate space for new node in enqueue()\n");
        exit(0); 
    } else {
		
    new->socket = socket;
    new->clientaddr = clientaddr;
        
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

/****
 * Return a job from the head of the queue and delete it.
 * 
 * arguments:
 *    clientaddr: The client IP and port
 * return:
 *    The socket with a waiting request
 * 
*/
int Dequeue(struct sockaddr_in *clientaddr)
{  
	  int socket = 0;
	  // If there are no elements we return NULL
    if(front != NULL) 
    {
		 node_t *ptr = front;
        socket = ptr->socket;
        *clientaddr = ptr->clientaddr;
        front = front->next;
        
        // If there are no more elements set the rear to NULL
        if (front == NULL) { rear = NULL; }
        free(ptr);
    }

    return socket;
}        

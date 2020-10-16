/*
 Linked list implementation of queue, new elements are appended
 Inspired by https://www.javatpoint.com/linked-list-implementation-of-queue
*/
typedef struct node node_t;
struct node {     
    node_t *next;  
    char data[];
};

node_t *front;
node_t *rear;

// Append a new job the back of the queue
void queue(char *job)  
{  
	// Allocate space for the new element
	node_t *ptr;
	ptr = (node_t *) malloc (sizeof(node_t));  
	
	// Check if successful
    if(ptr == NULL) {  
        printf("Failed to allocate space for new node.\n");  
        fflush(stdout);
        exit(0); 
    } else {
		strcpy(ptr->data, job);
        // If the queue is empty we set the pointers to this job
        if(front == NULL) {  
            front = ptr;  
            rear = ptr;   
            front->next = NULL;  
            rear->next = NULL;  
        // If the queue has elements we append to the rear
        } else {  
            rear->next = ptr;  
            rear = ptr;  
            rear->next = NULL;  
        }  
    }
    // Let threads know there is work to do
    int error = pthread_cond_signal(&conditional);
    if (error) printf("Failed to signal threads in queue(): %d", error); 
}

// Return a job from the head of the queue and delete it
char* dequeue()  
{  
	char *job;
	// If there are no elements we do nothing
    if(front == NULL) {
		printf("Nothing to dequeue.");
		fflush(stdout);
        exit(0);
    // Otherwise we return the data and delete the node
    } else {  
		node_t *ptr;
        ptr = front;
        asprintf(&job, (char*)ptr->data);
        front = front->next;  
        free(ptr);
    }
    return job;
}        

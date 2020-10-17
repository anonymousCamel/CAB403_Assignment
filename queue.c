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
void enqueue(char *job)  
{  
	// Allocate space for the new element
	node_t *new = (node_t *) malloc (sizeof(node_t));  
	
	// Check if successful
    if(new == NULL) {  
        perror("Failed to allocate space for new node.\n");
        exit(0); 
    } else {
		strcpy(new->data, job); // Set the data for the new node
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
char* dequeue()  
{  
	char *job;
	// If there are no elements we return NULL
    if(front == NULL) {
		return NULL;
    // Otherwise we return the data and delete the node
    } else {  
		node_t *ptr = front;
        asprintf(&job, (char*)ptr->data);
        front = front->next;
        // If there are no more elements set the rear to NULL
        if (front == NULL) { rear = NULL; }
        free(ptr);
    }
    return job;
}        

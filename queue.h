#ifndef QUEUE_H
#define QUEUE_H
/*
 Linked list implementation of queue, new elements are appended
 Inspired by https://www.javatpoint.com/linked-list-implementation-of-queue
*/

typedef struct node node_t;
struct node {     
    node_t *next;  
    int socket;
    struct sockaddr_in clientaddr;
};

node_t *front;
node_t *rear;

void Enqueue(int socket, struct sockaddr_in clientaddr);
int Dequeue(struct sockaddr_in *clientaddr);

#endif

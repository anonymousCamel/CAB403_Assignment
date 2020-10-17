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
    socklen_t clientaddr_len;
};

node_t *front;
node_t *rear;

void enqueue(int socket, struct sockaddr_in clientaddr, socklen_t clientaddr_len);
int dequeue(struct sockaddr_in *clientaddr, socklen_t *clientaddr_len);

#endif
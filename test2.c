#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <signal.h>

void handler()
{
    printf("Caught SIGTERM\n");
}

int main(int argc, char **argv) 
{

    // signal(SIGTERM, SIG_IGN);

    printf("I received %d arguments\n", argc);

    for(int i = 0; i < argc - 1; i++)
        printf("Arg[%d]: %s\n", i, argv[i]);

    printf("Sleeping for 30 second...\n");
    sleep(30);

    fprintf(stderr, "I just slept for 30 seconds! Oh and this is in stderror ^^\n");

    printf("Returning with a status code of 5\n");

    return 5;
}

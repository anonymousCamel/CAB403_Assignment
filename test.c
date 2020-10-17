#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv) 
{
    printf("I received %d arguments\n", argc);

    for(int i = 0; i < argc - 1; i++)
        printf("Arg[%d]: %s\n", i, argv[i]);

    printf("Sleeping for 1 second...\n");
    sleep(1);

    fprintf(stderr, "I just slept for 1 second! Oh and this is in stderror ^^\n");

    printf("Returning with a status code of 5\n");

    return 5;
}

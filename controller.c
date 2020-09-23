#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>

/* 
	Headers for argp command line functions.
*/
#include <argp.h>
#define MAX_INPUT_CMDS 12 // Max number of commands allowed
#define MIN_INPUT_CMDS 3 // "address port mem" is the shortest accepted input
#define MSG_MAX_SIZE 500 // Size of the entire input argument

// Program documentation
static char doc[] = "-- CAB403 2020 -- by Ahmed and Pat --";
static char args_doc[] = "<address> <port> {[-o out_file] [-log log_file] [-t seconds] <file> [args ...]| mem [pid] | memkill <percent>}";

/*
 Options struct to communicate with parse_opt has fields: {NAME, KEY, ARG, FLAGS, DOC}.
 Only used for option arguments with one character key.
*/
static struct argp_option options[] =
{
  {"out_file", 'o', "out_file", 0, "Redirects stdout and stderr of executed <file> to out_file"},
  {"seconds",   't', "sigterm_timeout", 0, "Specifies the timeout of SIGTERM to be sent"},
  {"log_flag",   'l', "log_flag", 0, "Specifies if -log was in the input using 'og'"},
  {0}
};

// This struct is used to communicate with parse_opt
struct arguments
{
  char *args[MAX_INPUT_CMDS]; // Accepts maxmimum command length (8) + 6 additional args
  char *out_file;             // Argument for -o
  char *sigterm_timeout;      // Argument for -t
  char *log_flag;			  // Argument for -l (-log)
};

// This parser is field 2 in ARGP with parameters: KEY, ARG, STATE.
static error_t parse_opt (int key, char *arg, struct argp_state *state)
{
  // Get the input arguement from arg_parse which points to the arguements struct
  struct arguments *arguments = state->input;

  switch (key)
    {
	// If we found -o we note the file to output to
    case 'o':
      arguments->out_file = arg;
      break;
     // If we found -t we capture the arguement in the arguements struct
    case 't':
      arguments->sigterm_timeout = arg;
      break;
      // All options must come before the filename so we know arg3 is the log_file if this flag is set to 'x'
    case 'l':
	  arguments->log_flag = arg;
      break;
    // need to research !!!!
    case ARGP_KEY_ARG:
      if (state->arg_num >= MAX_INPUT_CMDS)
	  {
		printf("The maximum number of optional commands is 12.\n");
	    argp_usage(state); // !!! not sure what this does
	  }
      arguments->args[state->arg_num] = arg; // !!! or this
      break;
    // need to research !!!!
    case ARGP_KEY_END:
      if (state->arg_num < MIN_INPUT_CMDS)
	  {
		printf("The min number of arguements is 3. Use --help for info.\n");
		argp_usage (state);
	  }
      break;
    // Otherwise return an error
    default:
      return ARGP_ERR_UNKNOWN;
    }
  return 0;
}

// The parser for argp
static struct argp argp = { options, parse_opt, args_doc, doc };

void sendMessage(int fd, const char *msg)
{
    int len = strlen(msg);
    uint32_t netLen = htonl(len);
    send(fd, &netLen, sizeof(netLen), 0);
    if (send(fd, msg, len, 0) != len) {
        fprintf(stderr, "send did not send all data\n");
        exit(1);
    }
}

int main(int argc, char **argv)
{
	// Create and set default values
	struct arguments arguments;
    arguments.out_file = "-";
    arguments.sigterm_timeout = "-";
    arguments.log_flag = "-";
    
    // Send all input to argp_parse
    argp_parse (&argp, argc, argv, 0, 0, &arguments);
    
    /* Process the input */
    
    /* Create the connection to send on */
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket() failed");
        return 1;
    } else if (fd == 0) {
		printf("fd was 0");
	}

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    if (inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1) {
        perror("inet_pton() failed");
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(12345);

    // connect
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect() failed");
        return 1;
    }
    
    /* Send the message to overseer */
	
	/* the following is an attempt to send over input string  */
	char msg_sent[MSG_MAX_SIZE];  // we need to make this able to handle arbitrary amount of optional args!!!!!!!!!
	/*sprintf(msg_sent, "%s %s %s %s %s %s %s %s %s %s %s %s %s %s", arguments.args[0], arguments.args[1], 
			arguments.out_file, arguments.sigterm_timeout, arguments.args[2], arguments.args[3], 
			arguments.args[4], arguments.args[5], arguments.args[6], arguments.args[7], 
			arguments.args[8], arguments.args[9], arguments.args[10], arguments.args[11]);*/
	
    sprintf(msg_sent, "%s %s %s %s %s %s\n", arguments.args[0], arguments.args[1], arguments.out_file, arguments.sigterm_timeout, arguments.log_flag, arguments.args[2]);
	printf("Controller sending input to Overseer...\n");
    sendMessage(fd, msg_sent);
    printf("Controller terminating...\n");

    if (shutdown(fd, SHUT_RDWR) == -1) {
        perror("shutdown() failed");
        return 1;
    }

    close(fd);
    return 0;
}

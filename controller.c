#define _GNU_SOURCE // Used by asprintf()
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <math.h>
#include <stdbool.h>

// Request type enum
enum request{file_processing, mem, memkill};

/*
   Headers should all go in the header include file later !!!!!!!!!!
   IP validation
*/
#include <ctype.h>
#define MAX_IP_ADDR_LEN 16 // Including '\0'
// Used in IP Validation - thanks to TutorialsPoint: https://www.tutorialspoint.com/c-program-to-validate-an-ip-address
int validate_ip(char *ip);
int validate_number(char *str);

/*
 Numeric validation from https://rosettacode.org/wiki/Determine_if_a_string_is_numeric#C
*/
int is_num (const char * s)
{
    if (s == NULL || *s == '\0' || isspace(*s))
      return 0;
    char * p;
    strtod (s, &p);
    return *p == '\0';
}

/*
	Headers for argp command line functions.
*/
#include <argp.h>
#define MIN_INPUT_CMDS 3 // "address port mem" is the shortest accepted input
#define MSG_MAX_SIZE 500 // Size of the entire input argument
#define ARG_MAX_SIZE 100 // Size of a given arg
void attempt_connection(int argc);

// Program documentation
static char doc[] = "-- CAB403 2020 -- by Ahmed and Pat --";
static char args_doc[] = "<address> <port> {[-o out_file] [-log log_file] [-t seconds] <file> [args ...] | mem [pid] | memkill <percent>}";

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
  char *out_file;             // Argument for -o
  char *sigterm_timeout;      // Argument for -t
  char *log_flag;			  // Argument for -l (-log)
  char *args[];				  // Flexible array must come last
};
struct arguments arguments; // Global declaration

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
	// Process the arguments
    case ARGP_KEY_ARG:
      arguments->args[state->arg_num] = arg;
      break;
    // Minimum number of args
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

/* 
 Transmit the message to Overseer
 */
void send_input(int fd, const char *msg)
{
    int len = strlen(msg);
    uint32_t netLen = htonl(len);
    send(fd, &netLen, sizeof(netLen), 0);
    if (send(fd, msg, len, 0) != len) {
        fprintf(stderr, "send did not send all data\n");
        exit(1);
    }
}

/*
 Entry point of the program
 */
int main(int argc, char **argv)
{
	// Create and set default values
    arguments.out_file = "-";
    arguments.sigterm_timeout = "-";
    arguments.log_flag = "-";
    
    // Send all input to argp_parse
    argp_parse (&argp, argc, argv, 0, 0, &arguments);
    
    /* Process the input */
    int result = validate_ip(arguments.args[0]);
    if (result == 0) {
		fprintf(stderr, "Could not connect to Overseer at <%s> <%s>\n", arguments.args[0], arguments.args[1]);
		exit(0);
	} else {
		attempt_connection(argc);
	}
	return 0;
}
		

/*
 Create the connection to send on
 */
void attempt_connection(int argc)
{
			// Create a socket to communicate on
			int fd = socket(AF_INET, SOCK_STREAM, 0);
			if (fd == -1) {
				perror("socket() failed");
			} else if (fd == 0) {
				printf("fd was 0");
			}

			struct sockaddr_in addr;
			memset(&addr, 0, sizeof(addr));
			char ip[MAX_IP_ADDR_LEN];
			strcpy(ip, arguments.args[0]);
			if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
				perror("inet_pton() failed");
			}

			addr.sin_family = AF_INET;
			// Extract the port from the input
			int port = atoi(arguments.args[1]);
			if (port == 0) {
				fprintf(stderr, "Could not connect to Overseer at <%s> <%s>\n", arguments.args[0], arguments.args[1]);
				exit(0);
			}
			addr.sin_port = htons(port);
			

			// Connect
			if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
				perror("connect() failed");
			}
			
			/* Prepare to send the message to overseer */
			char usage_str[strlen(args_doc) + 1];
			strcpy(usage_str, args_doc);
			char *msg_sent;
			bool valid = false;
			
			// Check if first arg after addr and port is mem command
			if (strcmp(arguments.args[2], "mem") == 0) {
					// mem does not require an argument
					if (argc == 4) {
							asprintf(&msg_sent, "%d::", mem);
							valid = true;
					// One optional numerical argument allowed
					} else if (argc == 5) {
							// Check if the arg is numeric
							if (is_num(arguments.args[3]) != 0) {
								asprintf(&msg_sent, "%d::%s", mem, arguments.args[3]);
								valid = true;
							}
					}
			// Check is first arg after addr and port is memkill command
			} else if (strcmp(arguments.args[2], "memkill") == 0) {
					// memkill requires one numerical argument
					if (argc == 5) {
							// Check if numeric
							if (is_num(arguments.args[3]) != 0) {
								float percent = strtod(arguments.args[3], NULL);
								if (percent < 100 && percent > 0) {
									asprintf(&msg_sent, "%d::%.2f", memkill, percent);
									valid = true;
								}
							}
					}
			// Otherwise must be file processing command
			} else {
				asprintf(&msg_sent, "todo");
				//sprintf(msg_sent, "%s %s %s %s %s %s\n", arguments.out_file, arguments.sigterm_timeout, arguments.log_flag, arguments.args[2], arguments.args[3], arguments.args[4]);
			}
			
			if (!valid) {
				fprintf(stderr, "Usage: %s\n", usage_str);
				exit(0);
			}
			
			send_input(fd, msg_sent);

			if (shutdown(fd, SHUT_RDWR) == -1) {
				perror("shutdown() failed");
			}

			close(fd);
}

/*
 IP Validation by TutorialsPoint - https://www.tutorialspoint.com/c-program-to-validate-an-ip-address
*/
int validate_ip(char *ip) { // check whether the IP is valid or not
   int num, dots = 0;
   char *ptr;
   if (ip == NULL) { return 0; }
   char copy[MSG_MAX_SIZE];
   strcpy(copy, ip);
   ptr = strtok(copy, "."); // cut the string using dor delimiter
   if (ptr == NULL) { return 0; }
   while (ptr) {
	   // check whether the sub string is holding only number or not
      if (!validate_number(ptr)) { return 0; }
      num = atoi(ptr); // convert substring to number
      if (num >= 0 && num <= 255) {
            ptr = strtok(NULL, "."); //cut the next part of the string
            if (ptr != NULL) { dots++; } //increase the dot count
      } else { return 0; }
    }
    if (dots != 3) { return 0; } // if the number of dots are not 3, return false
    return 1; // must be valid IP addr
}
// Also used in IP validation by TutorialsPoint
int validate_number(char *str) {
   while (*str) {
      if(!isdigit(*str)){ // if the character is not a number, return false
         return 0;
      }
      str++; // point to next character
   }
   return 1;
}

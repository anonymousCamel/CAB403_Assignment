# Inspired by: https://www.cs.colostate.edu/~cs157/LectureMakefile.pdf

CC			= gcc
CFLAGS		= -Wall -g
LDFLAGS		= -pthread -lm
OVERSEER_OBJFILES	= overseer.o queue.o
OVERSEER		= overseer
CONTROLLER_OBJFILES	= controller.o
CONTROLLER		= controller


all: $(OVERSEER) $(CONTROLLER) cleanup

$(OVERSEER): $(OVERSEER_OBJFILES)
	$(CC) $(CFLAGS) -o $(OVERSEER) $(OVERSEER_OBJFILES) $(LDFLAGS)

$(CONTROLLER): $(CONTROLLER_OBJFILES)
	$(CC) $(CFLAGS) -o $(CONTROLLER) $(CONTROLLER_OBJFILES) $(LDFLAGS)

cleanup:
	rm -f $(OVERSEER_OBJFILES)
	rm -f $(CONTROLLER_OBJFILES)

clean:
	rm -f $(OVERSEER_OBJFILES) $(OVERSEER) *~
	rm -f $(CONTROLLER_OBJFILES) $(CONTROLLER) *~

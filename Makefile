# Inspired by: https://www.cs.colostate.edu/~cs157/LectureMakefile.pdf

CC			= gcc
CFLAGS		= -Wall -g
LDFLAGS		= -pthread -lm
OBJFILES	= overseer.o queue.o process.o
TARGET		= overseer


all: $(TARGET)

$(TARGET): $(OBJFILES)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJFILES) $(LDFLAGS)

clean:
	rm -f $(OBJFILES) $(TARGET) *~
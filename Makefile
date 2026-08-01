CC=gcc

all: main

main: main.c
	$(CC) -Wextra -Wall -o m main.c -lncurses

clean:
	rm m


all:
	gcc -Wall -o watchdog watchdog.c workers.c
clean:
	rm -f watchdog watchdog.log

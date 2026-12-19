/* workers.c - sample "child programs" that the watchdog supervises.
   Each one behaves differently so we can test every outcome. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "workers.h"

static void good_task(void) {          /* finishes normally */
    for (int i = 1; i <= 3; i++) {
        printf("  [good] working... %d\n", i);
        fflush(stdout);
        sleep(1);
    }
}

static void crash_task(void) {         /* exits with an error code */
    printf("  [crash] something went wrong, exiting with code 1\n");
    fflush(stdout);
    exit(1);
}

static void segfault_task(void) {      /* writes to a NULL pointer -> SIGSEGV */
    printf("  [segfault] writing to NULL pointer\n");
    fflush(stdout);
    int *p = NULL;
    *p = 5;
}

static void hang_task(void) {          /* stuck forever, uses no CPU */
    printf("  [hang] stuck forever...\n");
    fflush(stdout);
    while (1)
        sleep(1);
}

static void cpu_hog_task(void) {       /* infinite busy loop, 100% CPU */
    printf("  [cpu_hog] burning CPU...\n");
    fflush(stdout);
    volatile unsigned long x = 0;
    while (1)
        x++;
}

static void memory_hog_task(void) {    /* keeps asking for more memory */
    printf("  [memory_hog] eating memory...\n");
    fflush(stdout);
    while (1) {
        char *p = malloc(10 * 1024 * 1024);   /* 10 MB each time */
        if (p == NULL)
            exit(3);                          /* memory limit reached */
        memset(p, 1, 10 * 1024 * 1024);       /* really use it */
    }
}

Task tasks[] = {
    {"good",       good_task},
    {"crash",      crash_task},
    {"segfault",   segfault_task},
    {"hang",       hang_task},
    {"cpu_hog",    cpu_hog_task},
    {"memory_hog", memory_hog_task},
};
int task_count = sizeof(tasks) / sizeof(tasks[0]);

/* watchdog.c - Process Watchdog: a parent that starts, watches and controls child processes.
   OS concepts: fork(), waitpid(), exit status, signals, resource limits (setrlimit). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <stdarg.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include "workers.h"

#define CPU_LIMIT_SEC    2     /* max CPU time a child may use */
#define MEMORY_LIMIT_MB  200   /* max memory a child may use */
#define TIMEOUT_SEC      5     /* max running time (catches hung programs) */
#define MAX_RESTARTS     1     /* how many times a failed child is retried */
#define LOG_FILE         "watchdog.log"

FILE *logfile;

void logmsg(const char *fmt, ...) {
    char timebuf[16], line[256];
    time_t now = time(NULL);
    strftime(timebuf, sizeof(timebuf), "%H:%M:%S", localtime(&now));

    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);

    printf("%s  %s\n", timebuf, line);
    fflush(stdout);
    fprintf(logfile, "%s  %s\n", timebuf, line);
    fflush(logfile);
}

/* Child side: set limits, then run the task */
void run_child(Task *t) {
    struct rlimit cpu = { CPU_LIMIT_SEC, CPU_LIMIT_SEC + 1 };
    struct rlimit mem = { MEMORY_LIMIT_MB * 1024UL * 1024UL, MEMORY_LIMIT_MB * 1024UL * 1024UL };
    setrlimit(RLIMIT_CPU, &cpu);
    setrlimit(RLIMIT_AS, &mem);

    t->run();
    _exit(0);                         /* finished normally */
}

/* Turn the status from waitpid() into text. Returns 1 if the child was OK. */
int describe(int status, char *text) {
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        if (code == 0) { strcpy(text, "finished normally"); return 1; }
        if (code == 3) { strcpy(text, "memory limit exceeded (malloc failed)"); return 0; }
        sprintf(text, "crashed with error (exit code %d)", code);
        return 0;
    }
    int sig = WTERMSIG(status);
    if (sig == SIGXCPU)
        strcpy(text, "CPU time limit exceeded (killed by SIGXCPU)");
    else
        sprintf(text, "killed by signal %d (%s)", sig, strsignal(sig));
    return 0;
}

/* Parent side: start child, monitor it, return 1 if it finally succeeded */
int watch(Task *t, char *finaltext) {
    for (int attempt = 1; attempt <= MAX_RESTARTS + 1; attempt++) {
        fflush(NULL);                 /* flush buffers so the child does not copy them */
        pid_t pid = fork();
        if (pid == 0)
            run_child(t);             /* never returns */

        logmsg("START   %-10s pid=%d attempt=%d", t->name, pid, attempt);

        time_t start = time(NULL);
        int status = 0, timed_out = 0;
        while (1) {
            pid_t done = waitpid(pid, &status, WNOHANG);   /* check without blocking */
            if (done != 0)
                break;
            if (time(NULL) - start > TIMEOUT_SEC) {        /* stuck too long */
                logmsg("TIMEOUT %-10s pid=%d running > %ds, sending SIGKILL", t->name, pid, TIMEOUT_SEC);
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);                  /* collect it (no zombie) */
                timed_out = 1;
                break;
            }
            usleep(100000);                                /* wait 0.1 s */
        }

        int ok;
        if (timed_out) {
            sprintf(finaltext, "hung, killed after %ds timeout", TIMEOUT_SEC);
            ok = 0;
        } else {
            ok = describe(status, finaltext);
        }
        logmsg("RESULT  %-10s %s", t->name, finaltext);

        if (ok)
            return 1;
        if (attempt <= MAX_RESTARTS)
            logmsg("RESTART %-10s trying again", t->name);
    }
    strcat(finaltext, " (gave up)");
    return 0;
}

int main(int argc, char *argv[]) {
    logfile = fopen(LOG_FILE, "a");
    if (logfile == NULL) { perror("log file"); return 1; }

    char results[32][128];
    const char *names[32];
    int n = 0;

    if (argc == 1) {                          /* no arguments: run all tasks */
        for (int i = 0; i < task_count; i++) {
            printf("\n=== Running task: %s ===\n", tasks[i].name);
            names[n] = tasks[i].name;
            watch(&tasks[i], results[n++]);
        }
    } else {                                  /* run only the named tasks */
        for (int a = 1; a < argc; a++) {
            int found = -1;
            for (int i = 0; i < task_count; i++)
                if (strcmp(argv[a], tasks[i].name) == 0) found = i;
            if (found < 0) { printf("Unknown task: %s\n", argv[a]); return 1; }
            printf("\n=== Running task: %s ===\n", tasks[found].name);
            names[n] = tasks[found].name;
            watch(&tasks[found], results[n++]);
        }
    }

    printf("\n========== SUMMARY ==========\n");
    for (int i = 0; i < n; i++)
        printf("%-12s %s\n", names[i], results[i]);

    fclose(logfile);
    return 0;
}

/* workers.h - list of sample child programs */
#ifndef WORKERS_H
#define WORKERS_H

typedef struct {
    const char *name;
    void (*run)(void);
} Task;

extern Task tasks[];
extern int task_count;

#endif

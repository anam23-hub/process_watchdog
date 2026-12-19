# process_watchdog
An OS project for process supervision

# Process Watchdog (C)

A small C program for Linux where a **parent process (the watchdog)** starts
**child processes**, watches them, and takes action when they crash, hang, or use
too many resources. It is a working **prototype** that demonstrates OS process
management with fork(), waitpid(), signals and resource limits.

## Files
| File | Purpose |
|------|---------|
| `watchdog.c` | The watchdog (parent). Starts children, sets limits, monitors, logs, restarts. |
| `workers.c`, `workers.h` | Sample child programs: good, crash, segfault, hang, cpu_hog, memory_hog. |
| `Makefile` | Compiles the project with one command. |
| `watchdog.log` | Created when you run it. Log of every start/result/restart. |

## Requirements
- Linux / Ubuntu (fork() and setrlimit() do not work on Windows; use Ubuntu or WSL)
- gcc and make:  `sudo apt install build-essential`

## How to compile
```bash
make
```
(or manually: `gcc -Wall -o watchdog watchdog.c workers.c`)

## How to run
```bash
# run every test task one after another
./watchdog

# run only some tasks
./watchdog good crash hang
```
Available tasks: `good`, `crash`, `segfault`, `hang`, `cpu_hog`, `memory_hog`

To clean up: `make clean`

## Settings (#define at the top of watchdog.c)
| Name | Default | Meaning |
|------|---------|---------|
| `CPU_LIMIT_SEC` | 2 | max CPU seconds per child |
| `MEMORY_LIMIT_MB` | 200 | max memory per child |
| `TIMEOUT_SEC` | 5 | max running time before the child is killed |
| `MAX_RESTARTS` | 1 | how many times a failed child is retried |

## How to add your own child program
Write a function in `workers.c` and add it to the `tasks[]` array.

## OS concepts used
`fork()`, `waitpid()`, exit status, signals (SIGKILL, SIGSEGV, SIGXCPU),
resource limits (`setrlimit`), zombie process prevention.


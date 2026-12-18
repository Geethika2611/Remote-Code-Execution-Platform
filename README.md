# Remote Code Execution Platform (RCEP)

A multi-threaded **remote code execution server written in C**. Clients connect over TCP, authenticate with a role, and submit **C, Python, or Java** programs. The server runs them on the host and returns the output, using a **producer-consumer architecture** with pipe-based IPC and a pool of worker threads.

Built for the Operating Systems lab. The focus is on systems concepts: threads, synchronization, IPC, file locking, and process control.

## Features

- **Concurrent clients**: each connection is handled by its own thread
- **Producer-consumer job pipeline**: client handler threads (producers) push jobs through a `pipe()` to a pool of **3 worker threads** (consumers)
- **Multi-language execution**: C (`gcc`), Python (`python3`), Java (`javac` + `java`)
- **Execution time limit**: programs are stopped after **3 seconds**
- **Role-based access control**: admin, user, and guest roles with different permissions
- **Job history**: view past submissions
- **Activity logging**: events are logged with `flock` file locking so concurrent writes do not corrupt the log
- **Safe temp-file handling**: source files are created with mode `0600`, and temp files are deleted after each run

## Architecture

```
 Client 1 ─┐
 Client 2 ─┼─► [ handle_client threads ] ──► pipe ──► [ 3 worker threads ] ──► executor ──► output
 Client N ─┘        (producers)            (Job*)          (consumers)
                          │                                     │
                          └────── mutex-protected shared state ─┘
                                  (history, guest counter, logs via flock)
```

1. The server listens on a TCP socket and spawns a thread per client.
2. The client handler authenticates the request and checks permissions for the command.
3. For a `SUBMIT`, the handler creates a `Job` (status `WAITING`) and writes its pointer into the pipe.
4. One of the 3 worker threads reads the job, runs it through the executor, and returns the result.
5. Shared data is protected with **mutexes**, and the activity log is protected with **`flock`**.

## Roles and permissions

| Role  | Submit code | View history | View users |
|-------|:-----------:|:------------:|:----------:|
| Admin | No          | Yes          | Yes        |
| User  | Yes         | Yes          | No         |
| Guest | Yes (max 2 jobs) | No      | No         |

Admin login is verified with credentials on the server.

## Supported languages

| Language | Identifier        | How it runs                                        |
|----------|-------------------|----------------------------------------------------|
| C        | `c`               | `gcc` compile, then run the binary under `timeout` |
| Python   | `python`, `py`    | `python3` under `timeout`                          |
| Java     | `java`            | `javac` compile, then `java` under `timeout`       |

Java programs should use a class named `Main`. The server renames it per job so concurrent jobs do not collide.

## Limits

| Limit              | Value                       |
|--------------------|-----------------------------|
| Execution time     | 3 seconds                   |
| Source code size   | under 4096 characters       |
| Output returned    | about 1 KB                  |
| Guest submissions  | 2 jobs                      |
| Worker threads     | 3                           |

## Project structure

| File | Purpose |
|------|---------|
| `server.c` | TCP server, per-client threads, command handling, job creation |
| `client.c` | Client program |
| `worker.c / .h` | Worker threads that consume jobs from the pipe |
| `executor.c / .h` | Writes source, compiles and runs code, enforces the time limit, cleans up |
| `job_queue.c / .h` | Job structure and queue helpers |
| `auth.c / .h` | Authentication and admin credential checks |
| `users.c / .h` | In-memory user list |
| `history.c / .h` | Job history |
| `logger.c / .h` | Activity logging with `flock` |
| `RCEP-Report.pdf` | Project report |

## Build and run

**Requirements:** Linux, `gcc`, `python3`, and a JDK (`javac`, `java`).

```bash
# Build the server
gcc -Wall -pthread -o server server.c auth.c executor.c history.c job_queue.c logger.c users.c worker.c

# Build the client
gcc -Wall -o client client.c

# Terminal 1: start the server (listens on port 8080)
./server

# Terminal 2: start a client
./client
```

## Concepts demonstrated

- POSIX threads (`pthread_create`) and a thread-per-client model
- Producer-consumer pattern over a pipe
- Mutexes for protecting shared state
- `flock` advisory file locking for concurrent log writes
- Process execution and time limits (`timeout`)
- TCP sockets (`socket`, `bind`, `listen`, `accept`)
- File permissions and temp-file cleanup

## Limitations

- Submitted code runs directly on the host with only a time limit. There is no sandbox, so run the server inside a VM or container.
- The time limit applies to the run step, not to compilation.
- Built as an academic project, not for production use.

## Report

See [`RCEP-Report.pdf`](./RCEP-Report.pdf) for the full design and analysis.

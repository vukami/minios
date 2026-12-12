#ifndef SYNC_SYNC_CMD_H
#define SYNC_SYNC_CMD_H

/* Entry point of "./minios sync ...". argv starts after the word "sync". */
int sync_main(int argc, char *argv[]);

/* One function per problem. argv starts after the problem name. */
int sync_race(int argc, char *argv[]);
int sync_pc(int argc, char *argv[]);
int sync_philo(int argc, char *argv[]);
int sync_barber(int argc, char *argv[]);

/* Brief §2: at most 64 threads at any time (main thread included). */
#define SYNC_MAX_THREADS 64

/* Helpers for option parsing shared by the problems. */
int sync_int_arg(int argc, char *argv[], int *i, const char *opt, int min);

#endif

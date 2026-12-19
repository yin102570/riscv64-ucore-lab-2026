#ifndef __USER_LIBS_ULIB_H__
#define __USER_LIBS_ULIB_H__

#include <defs.h>
#include <stdio.h>

void exit(int error_code);
int fork(void);
int wait(int *store);
int waitpid(int pid, int *store);
void yield(void);
int kill(int pid);
int getpid(void);
void pgdir(void);
unsigned int gettime_msec(void);
void lab6_setpriority(uint32_t priority);
void lab6_setschedhint(uint32_t hint);
uint32_t lab6_getrunticks(void);

void __panic(const char *file, int line, const char *fmt, ...);
#define panic(...) __panic(__FILE__, __LINE__, __VA_ARGS__)

#define assert(x)                                                      \
    do {                                                               \
        if (!(x)) {                                                    \
            cprintf("assertion failed: %s (%s:%d)\n", #x, __FILE__,    \
                    __LINE__);                                         \
            exit(-1);                                                  \
        }                                                              \
    } while (0)

#endif /* !__USER_LIBS_ULIB_H__ */

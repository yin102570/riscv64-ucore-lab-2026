#ifndef __USER_LIBS_SYSCALL_H__
#define __USER_LIBS_SYSCALL_H__

#include <defs.h>

int sys_exit(int error_code);
int sys_fork(void);
int sys_wait(int pid, int *store);
int sys_exec(const char *name, int len, unsigned char *binary, int size);
int sys_yield(void);
int sys_kill(int pid);
int sys_getpid(void);
int sys_putc(int c);
int sys_pgdir(void);
int sys_gettime(void);
void sys_lab6_set_priority(uint64_t priority);
void sys_lab6_set_sched_hint(uint64_t hint);
uint32_t sys_lab6_get_runtime_ticks(void);

#endif /* !__USER_LIBS_SYSCALL_H__ */

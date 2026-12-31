#ifndef __SYS_SWAP_H__
#define __SYS_SWAP_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define SWAP_EXTENT_SIZE 4096
#define SWAP_LOW_WATER	 (2 * 1024 * 1024)

struct swap_backend;
struct proc;
struct swapblock;

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
int sys_swapon(const char* path);
int sys_swapoff(const char* path);

int	      swap_enabled(void);
int	      swap_low_memory(void);
int	      swap_add_slice(dev_t dev, const char* name, int automatic);
unsigned long swap_free_extents(void);

int  swap_extent_alloc(size_t size, struct swap_backend** bep, long* offp);
void swap_extent_free(struct swap_backend* be, long off, size_t size);
void swap_extent_ref(struct swap_backend* be, long off, size_t size);
int  swap_extent_write(struct swap_backend* be, long off, void* data, size_t size);
int  swap_extent_read(struct swap_backend* be, long off, void* data, size_t size);

void swap_stat_out(size_t bytes);
void swap_stat_in(size_t bytes);
void swap_stat_evict(size_t bytes);
void swap_stat_fail(void);

int   proc_swap_pressure(void);
void* proc_swap_slot_reserve(struct proc* proc, size_t size);
void  proc_swap_slot_release(struct proc* proc, void* home);
int   proc_swap_slot_commit_exec(struct proc* proc, void* home, size_t size);
int   proc_swap_service(void);
void  proc_swap_pin(struct proc* proc, int pin);
void  proc_swap_ref(struct proc* proc);
void  proc_swap_unref(struct proc* proc);
#endif

__END_EXTERN_C__

#endif

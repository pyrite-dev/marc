#ifndef __SYS_APM_H__
#define __SYS_APM_H__

#include <sys/cdefs.h>

#define APM_DRIVER_MAGIC 0x4552
#define APM_PARTITION_MAGIC 0x504d

struct apm_driver_desc {
	unsigned short signature;
	unsigned short block_size;
	unsigned int   block_count;
} __packed;

struct apm_partition {
	unsigned short signature;
	unsigned short res1;
	unsigned int   map_count;
	unsigned int   start_block;
	unsigned int   block_count;
	char	       name[32];
	char	       type[32];
	unsigned int   data_start;
	unsigned int   data_count;
	unsigned int   status;
	unsigned int   boot_start;
	unsigned int   boot_size;
	unsigned int   boot_load;
	unsigned int   boot_load2;
	unsigned int   boot_entry;
	unsigned int   boot_entry2;
	unsigned int   boot_cksum;
	char	       processor[16];
} __packed;

#endif

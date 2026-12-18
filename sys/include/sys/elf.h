#ifndef __SYS_ELF_H__
#define __SYS_ELF_H__

#include <sys/cdefs.h>

struct elf32_ehdr {
	unsigned char  ident[16];
	unsigned short type;
	unsigned short machine;
	unsigned int   version;
	unsigned int   entry;
	unsigned int   phoff;
	unsigned int   shoff;
	unsigned int   flags;
	unsigned short ehsize;
	unsigned short phentsize;
	unsigned short phnum;
	unsigned short shentsize;
	unsigned short shnum;
	unsigned short shstrndx;
} __packed;

struct elf32_phdr {
	unsigned int type;
	unsigned int offset;
	unsigned int vaddr;
	unsigned int paddr;
	unsigned int filesz;
	unsigned int memsz;
	unsigned int flags;
	unsigned int align;
} __packed;

struct elf32_shdr {
	unsigned int name;
	unsigned int type;
	unsigned int flags;
	unsigned int addr;
	unsigned int offset;
	unsigned int size;
	unsigned int link;
	unsigned int info;
	unsigned int align;
	unsigned int entsize;
} __packed;

struct elf32_sym {
	unsigned int   name;
	unsigned int   value;
	unsigned int   size;
	unsigned char  info;
	unsigned char  other;
	unsigned short shndx;
} __packed;

struct elf32_rel {
	unsigned int offset;
	unsigned int info;
} __packed;

struct elf32_rela {
	unsigned int offset;
	unsigned int info;
	int	     addend;
} __packed;

struct elf32_dyn {
	unsigned int tag;
	union {
		unsigned int val;
		unsigned int ptr;
	} un;
} __packed;

#define ELF_ET_REL  1
#define ELF_ET_EXEC 2
#define ELF_ET_DYN  3

#define ELF_PT_LOAD    1
#define ELF_PT_DYNAMIC 2
#define ELF_PT_INTERP  3
#define ELF_PT_PHDR    6

#define ELF_SHT_PROGBITS 1
#define ELF_SHT_SYMTAB	 2
#define ELF_SHT_STRTAB	 3
#define ELF_SHT_RELA	 4
#define ELF_SHT_DYNAMIC	 6
#define ELF_SHT_NOBITS	 8
#define ELF_SHT_REL	 9
#define ELF_SHT_DYNSYM	 11

#define ELF_SHF_ALLOC 0x2

#define ELF_SHN_UNDEF  0
#define ELF_SHN_ABS    0xfff1
#define ELF_SHN_COMMON 0xfff2

#define ELF_AT_NULL   0
#define ELF_AT_PHDR   3
#define ELF_AT_PHENT  4
#define ELF_AT_PHNUM  5
#define ELF_AT_PAGESZ 6
#define ELF_AT_BASE   7
#define ELF_AT_ENTRY  9

#define STB_LOCAL  0
#define STB_GLOBAL 1
#define STB_WEAK   2

#define ELF32_ST_BIND(info) ((info) >> 4)
#define ELF32_ST_TYPE(info) ((info) & 0xf)
#define ELF32_R_SYM(info)   ((info) >> 8)
#define ELF32_R_TYPE(info)  ((info) & 0xff)

#define DT_NULL		0
#define DT_NEEDED	1
#define DT_PLTRELSZ	2
#define DT_PLTGOT	3
#define DT_HASH		4
#define DT_STRTAB	5
#define DT_SYMTAB	6
#define DT_RELA		7
#define DT_RELASZ	8
#define DT_RELAENT	9
#define DT_STRSZ	10
#define DT_SYMENT	11
#define DT_INIT		12
#define DT_FINI		13
#define DT_SONAME	14
#define DT_INIT_ARRAY	25
#define DT_FINI_ARRAY	26
#define DT_INIT_ARRAYSZ 27
#define DT_FINI_ARRAYSZ 28
#define DT_RPATH	15
#define DT_SYMBOLIC	16
#define DT_REL		17
#define DT_RELSZ	18
#define DT_RELENT	19
#define DT_PLTREL	20
#define DT_DEBUG	21
#define DT_TEXTREL	22
#define DT_JMPREL	23
#define DT_BIND_NOW	24
#define DT_RUNPATH	29
#define DT_FLAGS	30

#ifdef __LITTLE_ENDIAN__
#define ELF_ENDIAN 1
#else
#define ELF_ENDIAN 2
#endif

#endif

#include <sys/interrupt.h>
#include <sys/io.h>

#include <machine/pmap.h>
#include <machine/regs.h>

#include <stddef.h>
#include <string.h>

#define IDT_VECTORS  256
#define PIC_IRQ_BASE 0x20
#define SYSCALL_GATE 0x80
#define GATE_INTR_32 0x8e /* present, ring 0, 32-bit interrupt gate */
#define GATE_USER_32 0xee /* present, ring 3, 32-bit interrupt gate */

struct i386_desc {
	unsigned short limit_lo;
	unsigned short base_lo;
	unsigned char  base_mid;
	unsigned char  access;
	unsigned char  flags_limit_hi;
	unsigned char  base_hi;
} __packed;

struct i386_gate {
	unsigned short offset_lo;
	unsigned short selector;
	unsigned char  zero;
	unsigned char  access;
	unsigned short offset_hi;
} __packed;

struct i386_tss {
	unsigned int  link;
	unsigned int  esp0;
	unsigned int  ss0;
	unsigned int  esp1;
	unsigned int  ss1;
	unsigned int  esp2;
	unsigned int  ss2;
	unsigned int  cr3;
	unsigned int  eip;
	unsigned int  eflags;
	unsigned int  eax;
	unsigned int  ecx;
	unsigned int  edx;
	unsigned int  ebx;
	unsigned int  esp;
	unsigned int  ebp;
	unsigned int  esi;
	unsigned int  edi;
	unsigned int  es;
	unsigned int  cs;
	unsigned int  ss;
	unsigned int  ds;
	unsigned int  fs;
	unsigned int  gs;
	unsigned int  ldt;
	unsigned int  trap;
	unsigned int  iomap;
	unsigned char iomap_bitmap[8192];
} __packed;

static unsigned long long i386_gdt[7];
static struct i386_gate	  i386_idt[IDT_VECTORS];
static struct i386_tss	  i386_tss;

extern void* i386_idt_stubs[IDT_VECTORS];
extern void  _syscall_entry(void);
extern char  _int_stack[]; /* trap.s, 4096 bytes */
#define INT_STACK_TOP ((unsigned int)_int_stack + 4096)

static unsigned long long i386_seg_desc(unsigned int base, unsigned int limit, unsigned char access) {
	unsigned long long d = 0;

	d |= (unsigned long long)(limit & 0xffff);
	d |= (unsigned long long)(base & 0xffffff) << 16;
	d |= (unsigned long long)access << 40;
	d |= (unsigned long long)((limit >> 16) & 0xf) << 48;
	d |= (unsigned long long)0xc << 52;
	d |= (unsigned long long)(base >> 24) << 56;

	return d;
}

static unsigned long long i386_tss_desc(unsigned int base, unsigned int limit) {
	unsigned long long d = 0;

	d |= (unsigned long long)(limit & 0xffff);
	d |= (unsigned long long)(base & 0xffffff) << 16;
	d |= (unsigned long long)0x89 << 40;
	d |= (unsigned long long)((limit >> 16) & 0xf) << 48;
	d |= (unsigned long long)(base >> 24) << 56;

	return d;
}

static void i386_set_gate(unsigned int vector, void (*handler)(void), unsigned char access) {
	unsigned int offset = (unsigned int)handler;

	i386_idt[vector].offset_lo = offset & 0xffff;
	i386_idt[vector].selector  = I386_SEG_KCODE;
	i386_idt[vector].zero	   = 0;
	i386_idt[vector].access	   = access;
	i386_idt[vector].offset_hi = (offset >> 16) & 0xffff;
}

static void i386_pic_init(void) {
	outb(0x20, 0x11);
	outb(0xa0, 0x11);
	outb(0x21, PIC_IRQ_BASE);
	outb(0xa1, PIC_IRQ_BASE + 8);
	outb(0x21, 0x04);
	outb(0xa1, 0x02);
	outb(0x21, 0x01);
	outb(0xa1, 0x01);
	/* mask all but cascade; _intr_enable unmasks per IRQ.
	 * An unhandled level-triggered line (e.g. PCI) left
	 * unmasked would re-enter forever and hang the OS. */
	outb(0x21, 0xfb);
	outb(0xa1, 0xff);
}

static void i386_pic_mask(unsigned int irq, int mask) {
	unsigned short port = irq < 8 ? 0x21 : 0xa1;
	unsigned char  bit  = 1 << (irq & 7);
	unsigned char  v    = inb(port);

	outb(port, mask ? v | bit : v & ~bit);
}

void _intr_enable(unsigned int vector) {
	if(vector >= PIC_IRQ_BASE && vector < PIC_IRQ_BASE + 16)
		i386_pic_mask(vector - PIC_IRQ_BASE, 0);
}

void _intr_disable(unsigned int vector) {
	if(vector >= PIC_IRQ_BASE && vector < PIC_IRQ_BASE + 16)
		i386_pic_mask(vector - PIC_IRQ_BASE, 1);
}

void _intr_init(void) {
	struct {
		unsigned short limit;
		unsigned int   base;
	} __packed desc;
	int	   i;

	pmap_bootstrap();

	i386_gdt[0] = 0;			       /* null */
	i386_gdt[1] = i386_seg_desc(0, 0xfffff, 0x9a); /* kernel code */
	i386_gdt[2] = i386_seg_desc(0, 0xfffff, 0x92); /* kernel data */
	i386_gdt[3] = i386_seg_desc(0, 0xfffff, 0xfa); /* user code */
	i386_gdt[4] = i386_seg_desc(0, 0xfffff, 0xf2); /* user data */
	i386_gdt[5] = i386_tss_desc((unsigned int)&i386_tss, sizeof(i386_tss) - 1);
	i386_gdt[6] = i386_seg_desc(0, 0xfffff, 0xf2); /* user TLS (%gs) */

	memset(&i386_tss, 0, sizeof(i386_tss));
	memset(i386_tss.iomap_bitmap, 0xff, sizeof(i386_tss.iomap_bitmap));
	i386_tss.esp0  = INT_STACK_TOP;
	i386_tss.ss0   = I386_SEG_KDATA;
	i386_tss.iomap = offsetof(struct i386_tss, iomap_bitmap);

	desc.limit = sizeof(i386_gdt) - 1;
	desc.base  = (unsigned int)i386_gdt;

	__asm__ __volatile__("lgdt %0" ::"m"(desc));

	__asm__ __volatile__(
	    "movw %w0, %%ds\n\t"
	    "movw %w0, %%es\n\t"
	    "movw %w0, %%ss\n\t"
	    "ljmp $%c1, $1f\n\t"
	    "1:\n\t"
	    "ltr %w2"
	    :
	    : "r"((unsigned short)I386_SEG_KDATA), "i"(I386_SEG_KCODE), "r"((unsigned short)I386_SEG_TSS)
	    : "memory");

	for(i = 0; i < IDT_VECTORS; i++) i386_set_gate(i, (void (*)(void))i386_idt_stubs[i], GATE_INTR_32);

	i386_set_gate(SYSCALL_GATE, _syscall_entry, GATE_USER_32);

	desc.limit = sizeof(i386_idt) - 1;
	desc.base  = (unsigned int)i386_idt;

	__asm__ __volatile__("lidt %0" ::"m"(desc));

	i386_pic_init();

	/* Enable x87 FPU */
	{
		unsigned int eax, ebx, ecx, edx;
		unsigned int cr0, cr4;

		__asm__ __volatile__("cpuid"
				     : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
				     : "a"(1));

		if(edx & (1U << 25)) {
			__asm__ __volatile__("mov %%cr0, %0" : "=r"(cr0));
			cr0 &= ~((1U << 2) | (1U << 3));
			cr0 |= (1U << 1) | (1U << 5);
			__asm__ __volatile__("mov %0, %%cr0" ::"r"(cr0) : "memory");

			__asm__ __volatile__("mov %%cr4, %0" : "=r"(cr4));
			cr4 |= (1U << 9) | (1U << 10);
			__asm__ __volatile__("mov %0, %%cr4" ::"r"(cr4) : "memory");
		}
	}

	__asm__ __volatile__("sti");
}

void _intr_set(unsigned int vector, intr_raw_handler_t handler) {
	if(vector >= IDT_VECTORS) return;

	i386_set_gate(vector, (void (*)(void))handler, GATE_INTR_32);
	_intr_enable(vector);
}

void i386_vm86_iomap(int allow) {
	memset(i386_tss.iomap_bitmap, allow ? 0x00 : 0xff, sizeof(i386_tss.iomap_bitmap));
}

unsigned char inb(unsigned short port) {
	unsigned char value;

	__asm__ __volatile__("inb %w1, %b0" : "=a"(value) : "d"(port));

	return value;
}

unsigned short inw(unsigned short port) {
	unsigned short value;

	__asm__ __volatile__("inw %w1, %w0" : "=a"(value) : "d"(port));

	return value;
}

unsigned int inl(unsigned short port) {
	unsigned int value;

	__asm__ __volatile__("inl %w1, %0" : "=a"(value) : "d"(port));

	return value;
}

void outb(unsigned short port, unsigned char value) {
	__asm__ __volatile__("outb %b0, %w1" ::"a"(value), "d"(port));
}

void outw(unsigned short port, unsigned short value) {
	__asm__ __volatile__("outw %w0, %w1" ::"a"(value), "d"(port));
}

void outl(unsigned short port, unsigned int value) {
	__asm__ __volatile__("outl %0, %w1" ::"a"(value), "d"(port));
}

void insb(unsigned short port, void* data, unsigned int count) {
	__asm__ __volatile__("rep insb" : "+d"(port), "+c"(count), "+D"(data) : : "memory");
}

void insw(unsigned short port, void* data, unsigned int count) {
	__asm__ __volatile__("rep insw" : "+d"(port), "+c"(count), "+D"(data) : : "memory");
}

void insl(unsigned short port, void* data, unsigned int count) {
	__asm__ __volatile__("rep insl" : "+d"(port), "+c"(count), "+D"(data) : : "memory");
}

void outsb(unsigned short port, const void* data, unsigned int count) {
	__asm__ __volatile__("rep outsb" : "+d"(port), "+c"(count), "+S"(data) : : "memory");
}

void outsw(unsigned short port, const void* data, unsigned int count) {
	__asm__ __volatile__("rep outsw" : "+d"(port), "+c"(count), "+S"(data) : : "memory");
}

void outsl(unsigned short port, const void* data, unsigned int count) {
	__asm__ __volatile__("rep outsl" : "+d"(port), "+c"(count), "+S"(data) : : "memory");
}

void i386_tls_activate(unsigned int base) {
	i386_gdt[6] = i386_seg_desc(base, 0xfffff, 0xf2);
	__asm__ __volatile__(
	    "movw $0x33, %%ax\n\t"
	    "movw %%ax, %%gs"
	    :
	    :
	    : "eax", "memory");
}

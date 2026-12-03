#include <sys/proc.h>
#include <sys/thread.h>

#include <machine/regs.h>

#include <string.h>

#define THREAD_FRAME_SIZE 64

int _thread_init(thread_t* thread) {
	unsigned int  base;
	unsigned int  limit;
	unsigned int  fp;
	unsigned int* frame;

	if(thread == NULL || thread->stack_base == NULL) {
		return -1;
	}

	base  = (unsigned int)thread->stack_base;
	limit = base + thread->stack_size;

	if(limit < base) {
		return -1;
	}

	fp = (base + 63) & ~63;

	if(fp < base || fp > limit || limit - fp < THREAD_FRAME_SIZE) {
		return -1;
	}

	frame = (unsigned int*)fp;

	memset(frame, 0, THREAD_FRAME_SIZE);
	frame[0] = fp;
	frame[1] = fp + THREAD_FRAME_SIZE;
	frame[2] = (unsigned int)thread_start;

	thread->context.g0  = (unsigned int)thread;
	thread->context.pc  = 2;
	thread->context.ac  = 0;
	thread->context.pfp = fp;

	return 0;
}

void _vfork_context(thread_context_t* ctx, struct iregs* iregs, unsigned int retval) {
	ctx->g0	 = retval;
	ctx->g1	 = iregs->g1;
	ctx->g2	 = iregs->g2;
	ctx->g3	 = iregs->g3;
	ctx->g4	 = iregs->g4;
	ctx->g5	 = iregs->g5;
	ctx->g6	 = iregs->g6;
	ctx->g7	 = iregs->g7;
	ctx->g8	 = iregs->g8;
	ctx->g9	 = iregs->g9;
	ctx->g10 = iregs->g10;
	ctx->g11 = iregs->g11;
	ctx->g12 = iregs->g12;
	ctx->g13 = iregs->g13;
	ctx->g14 = iregs->g14;
	ctx->pc	 = iregs->pc | (1 << 13);
	ctx->ac	 = iregs->ac;
	ctx->pfp = iregs->pfp;
}

void _vfork_save(vfork_ctx_t* ctx, struct iregs* iregs) {
	unsigned int f = iregs->pfp;
	unsigned int next;

	__asm__ volatile("flushreg");

	ctx->n = 0;

	while(ctx->n < VFORK_MAX_FRAMES) {
		if(f == 0 || (f & 15) != 0) break;

		ctx->frame[ctx->n]  = f;
		ctx->hdr[ctx->n][0] = *(unsigned int*)(f + 0);
		ctx->hdr[ctx->n][1] = *(unsigned int*)(f + 4);
		ctx->hdr[ctx->n][2] = *(unsigned int*)(f + 8);
		ctx->n++;

		next = *(unsigned int*)f;
		if(next == f || next > f) break;

		f = next;
	}
}

void _vfork_restore(vfork_ctx_t* ctx, thread_context_t* thread_ctx) {
	unsigned int i;

	(void)thread_ctx;

	for(i = 0; i < ctx->n; i++) {
		*(unsigned int*)(ctx->frame[i] + 0) = ctx->hdr[i][0];
		*(unsigned int*)(ctx->frame[i] + 4) = ctx->hdr[i][1];
		*(unsigned int*)(ctx->frame[i] + 8) = ctx->hdr[i][2];
	}
}

.section .text

.global __tls_get_addr
.global ___tls_get_addr
.type __tls_get_addr,@function
.type ___tls_get_addr,@function
__tls_get_addr:
___tls_get_addr:
	movl %eax, %ecx
	movl %gs:0, %eax
	subl (%ecx), %eax
	addl 4(%ecx), %eax
	ret
.size __tls_get_addr, . - __tls_get_addr
.size ___tls_get_addr, . - ___tls_get_addr

# pthread_t __pthread_get_tp(void)
.global __pthread_get_tp
.type __pthread_get_tp,@function
__pthread_get_tp:
	movl %gs:0, %eax
	ret
.size __pthread_get_tp, . - __pthread_get_tp

.section .note.GNU-stack,"",@progbits

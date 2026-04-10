	.text
	.globl	array_sum
	.type	array_sum, @function
array_sum:
	# %rdi = array, %rsi = length, returns sum in %rax
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	testq	%rsi, %rsi
	je	.Ldone
	.p2align 4
.Lloop:
	prefetcht0	256(%rdi,%rcx,8)
	movq	(%rdi,%rcx,8), %r8     # indexed load — prefetch should target this
	addq	%r8, %rax
	addq	%r8, %rax              # filler so body is >=4 insns
	incq	%rcx
	cmpq	%rcx, %rsi
	jne	.Lloop
.Ldone:
	ret
	.size	array_sum, .-array_sum

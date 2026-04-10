	.text
	.globl	stride_8
	.type	stride_8, @function
stride_8:
	# array of int64, stride = 1 element * 8 bytes/elem = 8B/iter
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	.p2align 4
.L8:
	prefetcht0	512(%rdi,%rcx,8)
	movq	(%rdi,%rcx,8), %r8     # load
	addq	%r8, %rax
	addq	%r8, %rax
	incq	%rcx                    # delta=1
	.p2align 4
	cmpq	%rsi, %rcx
	jne	.L8
	ret
	.size	stride_8, .-stride_8

	.globl	stride_64
	.type	stride_64, @function
stride_64:
	# struct walk, stride = 8 * 8 = 64 B/iter (one cache line per iter)
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	.p2align 4
.L64:
	prefetcht0	512(%rdi,%rcx,8)
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$8, %rcx                # delta=8
	.p2align 4
	cmpq	%rsi, %rcx
	jne	.L64
	ret
	.size	stride_64, .-stride_64

	.globl	stride_huge
	.type	stride_huge, @function
stride_huge:
	# stride = 64 * 8 = 512 B/iter — too sparse, prefetch skipped
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	.p2align 4
.LH:
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$64, %rcx               # delta=64 -> stride 512B
	cmpq	%rsi, %rcx
	jne	.LH
	ret
	.size	stride_huge, .-stride_huge

	.text
	.globl	patterns
	.type	patterns, @function
patterns:
	# --- add2inc / sub2dec ---
	addq	$1, %rax        # -> incq %rax
	subq	$1, %rcx        # -> decq %rcx
	addq	$-1, %rdx       # -> decq %rdx
	subq	$-1, %rbx       # -> incq %rbx
	movq	%rax, %rax      # self-mov 64bit -> deleted

	# --- addadd: constant fold ---
	addq	$3, %rdi
	addq	$5, %rdi        # -> addq $8, %rdi (after add2inc inhibit)

	# --- addadd cancel to zero ---
	addq	$10, %rsi
	subq	$10, %rsi       # both deleted

	# --- redmov: load same memory twice ---
	movq	8(%rsp), %r8
	movq	8(%rsp), %r9    # -> movq %r8, %r9
	addq	%r8, %r9
	jne	.L_loop_top     # branch keeps flags live

	# --- redtest: arith already set ZF/SF ---
	addq	%r10, %r11
	testq	%r11, %r11      # -> deleted
	je	.L_loop_top

	# --- zee: 32-bit zero-ext idiom ---
	movl	(%rsp), %eax    # 32-bit write zero-extends
	movl	%eax, %eax      # -> deleted (ZEE)
	jmp	.L_loop_top

	# --- lea no-op ---
	leaq	(%r12), %r12    # -> deleted
	leaq	0(%r13), %r13   # -> deleted

	# --- missdisp: add then load-into-self ---
	addq	$16, %r14
	movq	(%r14), %r14    # -> movq 16(%r14), %r14
.L_loop_top:
	# --- LOOP16: this label is target of backward branch above ---
	movq	$0, %rax
	ret
	.size	patterns, .-patterns

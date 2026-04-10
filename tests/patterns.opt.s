	.text
	.globl	patterns
	.type	patterns, @function
patterns:
	# --- add2inc / sub2dec ---
	incq	%rax
	decq	%rcx
	decq	%rdx
	incq	%rbx

	# --- addadd: constant fold ---
	addq	$8, %rdi

	# --- addadd cancel to zero ---

	# --- redmov: load same memory twice ---
	movq	8(%rsp), %r8
	movq	%r8, %r9
	.p2align 4
	addq	%r8, %r9
	jne	.L_loop_top     # branch keeps flags live

	# --- redtest: arith already set ZF/SF ---
	addq	%r10, %r11
	je	.L_loop_top

	# --- zee: 32-bit zero-ext idiom ---
	movl	(%rsp), %eax    # 32-bit write zero-extends
	jmp	.L_loop_top

	# --- lea no-op ---

	# --- missdisp: add then load-into-self ---
	movq	16(%r14), %r14
.L_loop_top:
	# --- LOOP16: this label is target of backward branch above ---
	movq	$0, %rax
	ret
	.size	patterns, .-patterns

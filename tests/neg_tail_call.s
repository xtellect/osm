	.text
	.globl	neg_tail_call_test
	.type	neg_tail_call_test, @function
neg_tail_call_test:
	# NEGATIVE: function pushes %rbx onto the stack.
	# tail_call MUST NOT convert `call foo; ret` to `jmp foo` because
	# the stack has unpopped data — the callee would return to the wrong
	# address. The function must pop %rbx before returning.
	pushq	%rbx
	movq	%rdi, %rbx
	call	external_func
	addq	%rbx, %rax
	popq	%rbx
	ret
	.size	neg_tail_call_test, .-neg_tail_call_test

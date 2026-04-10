	.text
	.globl	pick_max
	.type	pick_max, @function
pick_max:
	# A simple if/else diamond: returns max(%rdi, %rsi).
	#   if (rsi > rdi) ret = rsi else ret = rdi
	# In branch form: cmp rdi, rsi; jg .Lalt; mov %rdi, %rax; jmp .Lend
	#                 .Lalt: mov %rsi, %rax; .Lend:
	# Should be rewritten to: mov %rdi, %rax; cmovg %rsi, %rax
	cmpq	%rdi, %rsi
	jg	.Lalt
	movq	%rdi, %rax
	jmp	.Lend
.Lalt:
	movq	%rsi, %rax
.Lend:
	ret
	.size	pick_max, .-pick_max

	.globl	cmov_imm_unsafe
	.type	cmov_imm_unsafe, @function
cmov_imm_unsafe:
	# This pattern uses immediates, which cmov can't take. The cmov
	# pass MUST refuse to rewrite (immediates aren't reg/mem).
	cmpq	$0, %rdi
	je	.LZ
	movq	$1, %rax
	jmp	.LD
.LZ:
	movq	$2, %rax
.LD:
	ret
	.size	cmov_imm_unsafe, .-cmov_imm_unsafe

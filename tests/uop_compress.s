	.text
	.globl	uop_test
	.type	uop_test, @function
uop_test:
	# --- mov $0 -> xor (flags dead, then ret) ---
	movq	$0, %rax        # -> xorl %eax, %eax
	ret

	.globl	cmp_test
	.type	cmp_test, @function
cmp_test:
	# --- cmp $0 -> test (always safe) ---
	cmpq	$0, %rdi        # -> testq %rdi, %rdi
	je	.Lzero
	movq	$1, %rax        # -> xorl %eax,%eax then... actually $1 not zero, leave alone
	ret
.Lzero:
	movq	$0, %rax        # -> xor (flags dead before ret)
	ret
	.size	cmp_test, .-cmp_test

	.globl	mov0_unsafe
	.type	mov0_unsafe, @function
mov0_unsafe:
	# --- mov $0 with flags live: must NOT rewrite ---
	addq	%rdi, %rsi      # sets all 6 flags
	movq	$0, %rax        # downstream uses CF
	jc	.Lcarry         # consumes CF -> mov $0 must stay
	ret
.Lcarry:
	ret
	.size	mov0_unsafe, .-mov0_unsafe

	.text
	.globl	avx_to_external
	.type	avx_to_external, @function
avx_to_external:
	# Uses AVX (vaddps), then calls printf (external @PLT). The pass
	# should inject vzeroupper before the call.
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	vmovaps	%ymm0, (%rsi)
	call	printf@PLT
	ret
	.size	avx_to_external, .-avx_to_external

	.globl	avx_to_local
	.type	avx_to_local, @function
avx_to_local:
	# Uses AVX, then calls a LOCAL function (also defined in this file).
	# The pass should NOT inject vzeroupper — local callees were
	# already optimized by osm.
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	call	avx_to_external
	ret
	.size	avx_to_local, .-avx_to_local

	.globl	no_avx_call
	.type	no_avx_call, @function
no_avx_call:
	# No AVX use at all — must NOT inject vzeroupper.
	movq	%rdi, %rax
	call	printf@PLT
	ret
	.size	no_avx_call, .-no_avx_call

	.globl	avx_after_call
	.type	avx_after_call, @function
avx_after_call:
	# AVX use comes AFTER the call. Must NOT inject (no AVX state when
	# the call happens).
	call	printf@PLT
	vmovaps	(%rdi), %ymm0
	ret
	.size	avx_after_call, .-avx_after_call

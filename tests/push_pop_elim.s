	.text
	.globl	push_pop_elim_test
	.type	push_pop_elim_test, @function
push_pop_elim_test:
	# push+pop of same reg with nothing between → deleted
	pushq	%rax
	popq	%rax
	ret
	.size	push_pop_elim_test, .-push_pop_elim_test

	.text
	.globl	port1_cluster
	.type	port1_cluster, @function
port1_cluster:
	# Three independent imuls (port 1 only) followed by an independent
	# add (general ALU). The scheduler should hoist the add up so it
	# overlaps with the imul cluster.
	addq	%r11, %rbx     # independent — should move up
	imulq	%r8,  %rax
	imulq	%r9,  %rcx
	imulq	%r10, %rdx
	ret
	.size	port1_cluster, .-port1_cluster

	.globl	port1_dep
	.type	port1_dep, @function
port1_dep:
	# Same shape, but the trailing add depends on the imul output.
	# Scheduler must NOT swap (RAW dep).
	imulq	%r8, %rax
	addq	%rax, %rbx     # reads %rax — must NOT move up
	ret
	.size	port1_dep, .-port1_dep

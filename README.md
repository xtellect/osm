# osm

Modern CPUs have odd edge cases where tiny changes in instruction layout, sometimes as small as adding a single `nop`, can noticeably change performance. 

Compilers don’t really deal with this because by the time they’re doing final codegen, they no longer track exact instruction sizes or how things will be laid out in the binary. This tool runs after that point: it looks at the actual encodings and tweaks them to avoid these low-level issues. You can use it directly (`./osm in.s -o out.s`) or drop it into your build by aliasing `as` so it transparently rewrites the assembly.

For most code, though, `gcc -O3` or `clang -O3` is already doing the important work: vectorization, inlining, scheduling, and gets you most of the way there. This optimizer is for the last few percent: tight loops, HPC kernels, or benchmarks where instruction layout itself starts to matter. It is currently only for x64. Support for other architectures is underway.

## Usage

Most safe and beneficial passes are enabled by default. Run `./osm --help` to see all toggles:

```
Options:
  -o FILE             write output to FILE  (use '-' for stdout)
  --no-align          skip cmp/jcc and loop alignment passes
  --no-uop-compress   skip mov$0->xor and cmp$0->test rewrites
  --no-stlf           skip store-to-load-forwarding bypass
  --no-frame-omit     keep dead pushq %rbp/movq %rsp,%rbp prologues
  --no-tail-call      keep call X; ret  pairs (don't convert to jmp)
  --no-schedule       skip single-port (P0/P1) cluster breaker
  --no-cmov           skip if/else diamond -> cmov rewriting
  --no-rat-stall      skip partial-register stall xor-insertion
  --no-dag-schedule   skip dependence-height list scheduler
  --no-vzeroupper     skip AVX-SSE transition guard insertion
  --pref-alias        inject NOPs to avoid prefetch load aliasing
  --branch-sep        inject NOPs to separate close branches
  --dce               run local dead code elimination
  --inc2add           convert inc/dec to add/sub
  --prefetch-nta      use prefetchnta instead of prefetcht0
  --nop-killer        remove compiler-generated NOPs
  --strength-reduce   convert imul by constant to lea/shift chains
  --dep-break         canonicalize dependency-breaking zero idioms
  --movzx-fold        eliminate redundant zero-extension chains
  --mem-fold          fold load+ALU into memory-operand ALU (micro-fuse)
  --jump-thread       thread branches past unconditional trampolines
  --lea-load-fuse     sink LEA address computation into subsequent load
  --prefetch          inject prefetcht0 in loops with indexed loads
  --rebind            experimental: rebind chains to globally dead regs
  --parallel          rewrite call/call pairs to osm_pair (link osm_runtime.o)
  --passes N          iterate peephole driver up to N times (default 4)
  --stats             print optimization counts to stderr
  --verbose           verbose progress
  --emit-runtime      write osm_runtime.c to stdout and exit
  --version           print version and exit
  -h, --help          this message
```

To utilize the `--parallel` auto-threading optimization pass, generate and link the companion runtime:
```bash
./osm --emit-runtime > osm_runtime.c
cc -O2 -c osm_runtime.c -pthread -o osm_runtime.o
cc your_optimized_code.s osm_runtime.o -pthread -o final_binary
```

| Pass | Description |
| :--- | :--- |
| `inc2add` | `inc` -> `add $1` when CF dead |
| `dce` | Backward-scan liveness dead code elimination |
| `nop_killer` | Delete `nop` and self-`xchg` padding |
| `kill_self_mov` | Delete identity `movq %rax, %rax` |
| `zee` | Zero-extension elimination (`movl %eax, %eax`) |
| `add2inc` | `add $1` -> `inc` when CF dead |
| `addadd` | `add $a; add $b` -> `add $(a+b)` |
| `redtest` | Delete `test %r,%r` when previous math set flags |
| `lea_simplify` | Delete identity `lea (%rax), %rax` |
| `missdisp` | `add $i,%r; mov(%r),%r` -> `mov i(%r),%r` |
| `stlf` | Store-to-load forwarding width-mismatch bypass |
| `redmov` | Cross-block redundant load elimination |
| `uop_compress` | Replace `mov $0` with `xor` (if flags dead) |
| `strength_reduce` | Convert `imul $C` to `lea`/shift chains |
| `dep_break` | Canonicalize dependency-breaking idioms (`sub %r,%r` -> `xor`) |
| `movzx_fold` | Redundant zero-extension chain elimination |
| `mem_fold` | Micro-fuse load + ALU into memory-operand ALU |
| `lea_load_fuse` | Sink LEA address into subsequent memory load |
| `test_fold` | Delete redundant `test` after flag-setting ALU |
| `const_fold` | Fold sequential `mov $A; add $B` to `mov $(A+B)` |
| `push_pop_elim` | Delete adjacent `push %r; pop %r` |
| `sign_ext_fold` | Delete `cltq`/`movslq` after 32-bit positive writes |
| `movabs_shrink` | Shrink `movabsq $small` to `movq $small` |
| `rebind` | Rebind register chains to globally-dead caller-saved regs |
| `frame_omit` | Delete dead stack frame prologs/epilogs |
| `branch_to_cmov` | Convert `if`/`else` diamonds to `cmov` |
| `parallel_calls` | Call-pair parallelization via `osm_pair` runtime injection |
| `rat_stall` | Break partial-register stalls with `xor` |
| `vzeroupper` | Inject AVX-SSE transition guards |
| `tail_call` | `call X; ret` -> `jmp X` |
| `jump_thread` | Thread branches past unconditional trampolines |
| `double_branch` | `jcc .L1; jmp .L2; .L1:` -> `jncc .L2` |
| `dag_schedule` | Dependence-height list scheduling (uops.info backed) |
| `schedule_port` | Single-port execution cluster breaker |
| `prefetch_indexed` | Stride-aware `prefetcht0` injection in loops |
| `align_cmp_jcc` | Align fusible `cmp`/`jcc` pairs to same 32B cache line |
| `align_loops` | 16-byte align loop headers |
| `pref_alias` | Inject NOPs for 256B prefetch IP-alias avoidance |
| `branch_separator` | Inject NOPs for 8-byte minimum branch separation |

The following catalog demonstrates exactly how the instruction stream is modified, extracted directly from the test suite.

**abi**
Dead frame setup — never references %rbp inside the body. Frame IS used (load through %rbp). Must NOT delete. call X; ret  with no stack manipulation -> jmp X Stack manipulation in body -> tail call must NOT fire

**Before**
```assembly
leaf_with_frame:
	pushq	%rbp
	movq	%rsp, %rbp
	addq	%rsi, %rdi
	movq	%rdi, %rax
	popq	%rbp
	ret
frame_used:
	pushq	%rbp
	movq	%rsp, %rbp
	movq	-8(%rbp), %rax
	popq	%rbp
	ret
tail_caller:
	movq	%rdi, %rax
	call	leaf_with_frame
	ret
tail_unsafe:
	subq	$16, %rsp
	movq	%rdi, (%rsp)
	call	leaf_with_frame
	addq	$16, %rsp
	ret
```
**After**
```assembly
leaf_with_frame:
	addq	%rsi, %rdi
	movq	%rdi, %rax
	ret
frame_used:
	pushq	%rbp
	movq	%rsp, %rbp
	movq	-8(%rbp), %rax
	popq	%rbp
	ret
tail_caller:
	movq	%rdi, %rax
	jmp	leaf_with_frame
tail_unsafe:
	subq	$16, %rsp
	movq	%rdi, (%rsp)
	call	leaf_with_frame
	addq	$16, %rsp
	ret
```

**align_cmp_jcc**
This function has a cmp/jcc pair that the alignment pass should keep within a single 32-byte cache line. Also tests add/jcc and test/jcc fusion pairs.

**Before**
```assembly
align_cmp_jcc_test:
	movq	%rdi, %rax
	cmpq	$10, %rax
	jge	.Lbig
	addq	$1, %rax
	testq	%rax, %rax
	je	.Lzero
	ret
.Lbig:
	subq	$10, %rax
	jne	.Ldone
.Lzero:
	xorl	%eax, %eax
.Ldone:
	ret
```
**After**
```assembly
align_cmp_jcc_test:
	movq	%rdi, %rax
	cmpq	$10, %rax
	jge	.Lbig
	addq	$1, %rax
	je	.Lzero
	nop
	nop
	ret
.Lbig:
	subq	$10, %rax
	nop
	nop
	nop
	jne	.Ldone
.Lzero:
	xorl	%eax, %eax
.Ldone:
	ret
```

**cmov**
A simple if/else diamond: returns max(%rdi, %rsi). if (rsi > rdi) ret = rsi else ret = rdi In branch form: cmp rdi, rsi; jg .Lalt; mov %rdi, %rax; jmp .Lend .Lalt: mov %rsi, %rax; .Lend: Should be rewritten to: mov %rdi, %rax; cmovg %rsi, %rax This pattern uses immediates, which cmov can't take. The cmov pass MUST refuse to rewrite (immediates aren't reg/mem).

**Before**
```assembly
pick_max:
	cmpq	%rdi, %rsi
	jg	.Lalt
	movq	%rdi, %rax
	jmp	.Lend
.Lalt:
	movq	%rsi, %rax
.Lend:
	ret
cmov_imm_unsafe:
	cmpq	$0, %rdi
	je	.LZ
	movq	$1, %rax
	jmp	.LD
.LZ:
	movq	$2, %rax
.LD:
	ret
```
**After**
```assembly
pick_max:
	cmpq	%rdi, %rsi
	movq	%rdi, %rax
	cmovgq	%rsi, %rax
.Lalt:
.Lend:
	ret
cmov_imm_unsafe:
	testq	%rdi, %rdi
	je	.LZ
	movq	$1, %rax
	jmp	.LD
.LZ:
	movq	$2, %rax
.LD:
	ret
```

**const_fold**
movq $10,%rax + addq $32,%rax → movq $42,%rax

**Before**
```assembly
const_fold_test:
	movq	$10, %rax
	addq	$32, %rax
	ret
```
**After**
```assembly
const_fold_test:
	movq	$42, %rax
	ret
```

**dag_sched**
A basic block with two long independent chains plus an unrelated load. The naive serial order is below; the DAG scheduler should interleave them so the critical path goes first.  Chain A (4 deps): rax = ((rdi*3) + rsi) ^ rdx Chain B (3 deps): rcx = (r8 + r9) - r10 Load   (1 step): r11 = (mem)

**Before**
```assembly
dag_demo:
	imulq	$3, %rdi, %rax    # A1: rax = rdi*3
	movq	(%r12), %r11      # L1: r11 = mem (independent)
	addq	%rsi, %rax        # A2: rax += rsi   (depends on A1)
	addq	%r8, %r9          # B1: r9 += r8     (independent of A)
	xorq	%rdx, %rax        # A3: rax ^= rdx   (depends on A2)
	subq	%r10, %r9         # B2: r9 -= r10    (depends on B1)
	addq	%r9, %rax         # JOIN
	addq	%r11, %rax        # consumes L1
	ret
```
**After**
```assembly
dag_demo:
	addq	%r8, %r9          # B1: r9 += r8     (independent of A)
	imulq	$3, %rdi, %rax    # A1: rax = rdi*3
	addq	%rsi, %rax        # A2: rax += rsi   (depends on A1)
	xorq	%rdx, %rax        # A3: rax ^= rdx   (depends on A2)
	subq	%r10, %r9         # B2: r9 -= r10    (depends on B1)
	movq	(%r12), %r11      # L1: r11 = mem (independent)
	addq	%r9, %rax         # JOIN
	addq	%r11, %rax        # consumes L1
	ret
```

**dce**
movl $5, %ecx is dead: %ecx is overwritten by movl $42 before any read. DCE should delete the first movl.

**Before**
```assembly
dce_test:
	movl	$5, %ecx
	movl	$42, %ecx
	movl	%ecx, %eax
	ret
```
**After**
```assembly
dce_test:
	movl	$42, %ecx
	movl	%ecx, %eax
	ret
```

**dep_break**
sub %eax,%eax should become xor %eax,%eax (dep-breaker canonical) sub %r11,%r11 should become xor (dep-breaker) xorpd %xmm0,%xmm0 should become xorps (shorter, same zero idiom) pcmpeqb %xmm1,%xmm1 should become pcmpeqd (Intel preferred)

**Before**
```assembly
dep_break_test:
	subl	%eax, %eax
	subq	%r11, %r11
	xorpd	%xmm0, %xmm0
	pcmpeqb	%xmm1, %xmm1
	ret
```
**After**
```assembly
dep_break_test:
	xorl %eax, %eax
	xorl %r11d, %r11d
	xorps %xmm0, %xmm0
	pcmpeqd %xmm1, %xmm1
	ret
```

**double_branch**
je .L1; jmp .L2; .L1:  →  jne .L2; .L1:

**Before**
```assembly
double_branch_test:
	cmpq	$0, %rdi
	je	.L1
	jmp	.L2
.L1:
	movq	$1, %rax
	ret
.L2:
	xorl	%eax, %eax
	ret
```
**After**
```assembly
double_branch_test:
	testq	%rdi, %rdi
	jne	.L2
.L1:
	movq	$1, %rax
	ret
.L2:
	xorl	%eax, %eax
	nop
	nop
	nop
	nop
	nop
	ret
```

**harvest**
A function with the textbook frame-pointer prologue/epilogue, but the body never uses %rbp as a frame base. r10 and r11 are used elsewhere in the block, so the rebinder can't pick them for the chain — it must fall through to %rbp. Pre-existing uses of r10 and r11 force the rebinder to harvest %rbp. Chain on %rax that the block-local rebinder will fire on.

**Before**
```assembly
harvest_demo:
	pushq	%rbp
	movq	%rsp, %rbp     # dead — body never uses %rbp
	movq	%rdi, %r10
	movq	%rsi, %r11
	addq	%r10, %r11
	movq	%rdi, %rax     # fresh write to %rax
	addq	%rsi, %rax     # chain use
	imulq	%rdx, %rax     # chain use
	movq	%rax, %rcx     # chain use
	movq	%r8, %rax      # chain terminator
	addq	%r9, %rax
	addq	%r11, %rax     # use of r11 result
	popq	%rbp
	ret
```
**After**
```assembly
harvest_demo:
	pushq	%rbp
	movq	%rdi, %r10
	movq	%rsi, %r11
	addq	%r10, %r11
	movq	%rdi, %rbp
	addq	%rsi, %rbp
	movq	%r8, %rax      # chain terminator
	imulq	%rdx, %rbp
	movq	%rbp, %rcx
	addq	%r9, %rax
	addq	%r11, %rax     # use of r11 result
	popq	%rbp
	ret
```

**inc2add**
inc should become add $1 when CF is dead (no CF consumer before ret)

**Before**
```assembly
inc2add_test:
	incq	%rdi
	movq	%rdi, %rax
	ret
```
**After**
```assembly
inc2add_test:
	addq	$1, %rdi
	movq	%rdi, %rax
	ret
```

**jump_thread**
Trampoline: je .Ltramp should become je .Lfinal

**Before**
```assembly
jump_thread_test:
	cmpq	$0, %rdi
	je	.Ltramp
	movq	$1, %rax
	ret
.Ltramp:
	jmp	.Lfinal
.Lfinal:
	xorl	%eax, %eax
	ret
```
**After**
```assembly
jump_thread_test:
	testq	%rdi, %rdi
	je	.Lfinal
	movq	$1, %rax
	ret
.Ltramp:
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	jmp	.Lfinal
.Lfinal:
	xorl	%eax, %eax
	nop
	ret
```

**lea_load_fuse**
leaq 8(%rdi,%rsi,4), %rcx ; movq (%rcx), %rax  with %rcx dead → movq 8(%rdi,%rsi,4), %rax

**Before**
```assembly
lea_load_fuse_test:
	leaq	8(%rdi,%rsi,4), %rcx
	movq	(%rcx), %rax
	ret
```
**After**
```assembly
lea_load_fuse_test:
	movq	8(%rdi,%rsi,4), %rax
	ret
```

**loop_test**


**Before**
```assembly
loop_sum:
	movq	$0, %rax
	movq	$10, %rcx
.L_loop:
	addq	%rcx, %rax
	subq	$1, %rcx
	jne	.L_loop
	ret
```
**After**
```assembly
loop_sum:
	movq	$0, %rax
	movq	$10, %rcx
.L_loop:
	addq	%rcx, %rax
	subq	$1, %rcx
	jne	.L_loop
	ret
```

**mem_fold**
movq (%rdi), %rcx ; addq %rcx, %rax  with %rcx dead after → addq (%rdi), %rax  (micro-fused, 1 fused-domain uop)

**Before**
```assembly
mem_fold_test:
	movq	(%rdi), %rcx
	addq	%rcx, %rax
	ret
```
**After**
```assembly
mem_fold_test:
	addq	(%rdi), %rax
	ret
```

**movabs_shrink**
movabsq with a value that fits in 32-bit sign-extended → movq

**Before**
```assembly
movabs_shrink_test:
	movabsq	$42, %rax
	movabsq	$-1, %rcx
	ret
```
**After**
```assembly
movabs_shrink_test:
	movq	$42, %rax
	movq	$-1, %rcx
	ret
```

**movzx_fold**
Pattern 1: 32-bit write + redundant self-move Pattern 2: movzbl from mem + redundant movzbl from reg Pattern 3: movzbl + redundant and $0xff

**Before**
```assembly
movzx_fold_test:
	addl	$1, %eax
	movl	%eax, %eax
	movzbl	(%rdi), %eax
	movzbl	%al, %eax
	movzbl	(%rdi), %ecx
	andl	$255, %ecx
	ret
```
**After**
```assembly
movzx_fold_test:
	addl	$1, %eax
	movzbl	(%rdi), %eax
	movzbl	(%rdi), %ecx
	ret
```

**nop_killer**


**Before**
```assembly
nop_killer_test:
	nop
	movq	%rdi, %rax
	nop
	nop
	xchg	%rax, %rax
	ret
```
**After**
```assembly
nop_killer_test:
	movq	%rdi, %rax
	ret
```

**parallel**
A deliberately slow leaf function. Returns its arg unchanged after a busy-loop proportional to ~250M iterations. The function osm --parallel will rewrite. Two calls to slow_fn with constant args, result1 saved to %rbx, combined with result2 via add. Returns 10+20 = 30.

**Before**
```assembly
slow_fn:
	movq	%rdi, %rax
	movq	$250000000, %rcx
.Lspin:
	subq	$1, %rcx
	jne	.Lspin
	ret
run_pair:
	pushq	%rbx
	movq	$10, %rdi
	call	slow_fn
	movq	%rax, %rbx
	movq	$20, %rdi
	call	slow_fn
	addq	%rbx, %rax
	popq	%rbx
	ret
```
**After**
```assembly
slow_fn:
	movq	%rdi, %rax
	movq	$250000000, %rcx
.Lspin:
	decq	%rcx
	jne	.Lspin
	ret
run_pair:
	pushq	%rbx
	movq	$10, %rsi
	movq	$20, %rdx
	leaq	slow_fn(%rip), %rdi
	subq	$16, %rsp
	movq	%rsp, %rcx
	leaq	8(%rsp), %r8
	call	osm_pair
	movq	(%rsp), %rbx
	movq	8(%rsp), %rax
	addq	$16, %rsp
	addq	%rbx, %rax
	popq	%rbx
	ret
```

**parallel_fib**
Recursive divide-and-conquer with a deliberately slow leaf so the parallel speedup is measurable. Two recursive self-calls whose args are computed via lea from a callee-saved register holding n. Slow leaf: busy-loop ~10M iters then return n.

**Before**
```assembly
fib_test:
	cmpq	$1, %rdi
	jle	.Lbase
	pushq	%rbx
	pushq	%r12
	movq	%rdi, %rbx          # save n to callee-saved %rbx
	leaq	-1(%rdi), %rdi       # arg1 = n - 1
	call	fib_test             # call 1
	movq	%rax, %r12           # save result1 to callee-saved %r12
	leaq	-2(%rbx), %rdi       # arg2 = n - 2 (reads %rbx, NOT %rax/%r12)
	call	fib_test             # call 2
	addq	%r12, %rax           # combine = result1 + result2
	popq	%r12
	popq	%rbx
	ret
.Lbase:
	movq	%rdi, %rax
	movq	$10000000, %rcx
.Lspin:
	subq	$1, %rcx
	jne	.Lspin
	ret
```
**After**
```assembly
fib_test:
	cmpq	$1, %rdi
	jle	.Lbase
	pushq	%rbx
	pushq	%r12
	movq	%rdi, %rbx          # save n to callee-saved %rbx
	subq	$24, %rsp
	leaq	-1(%rdi), %rsi
	leaq	-2(%rbx), %rdx
	leaq	fib_test(%rip), %rdi
	movq	%rsp, %rcx
	leaq	8(%rsp), %r8
	call	osm_pair
	movq	(%rsp), %r12
	movq	8(%rsp), %rax
	addq	$24, %rsp
	addq	%r12, %rax           # combine = result1 + result2
	popq	%r12
	popq	%rbx
	ret
.Lbase:
	movq	%rdi, %rax
	movq	$10000000, %rcx
.Lspin:
	decq	%rcx
	jne	.Lspin
	ret
```

**prefetch**
%rdi = array, %rsi = length, returns sum in %rax

**Before**
```assembly
array_sum:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	testq	%rsi, %rsi
	je	.Ldone
.Lloop:
	movq	(%rdi,%rcx,8), %r8     # indexed load — prefetch should target this
	addq	%r8, %rax
	addq	%r8, %rax              # filler so body is >=4 insns
	addq	$1, %rcx
	cmpq	%rcx, %rsi
	jne	.Lloop
.Ldone:
	ret
```
**After**
```assembly
array_sum:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
	testq	%rsi, %rsi
	je	.Ldone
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
```

**push_pop_elim**
push+pop of same reg with nothing between → deleted

**Before**
```assembly
push_pop_elim_test:
	pushq	%rax
	popq	%rax
	ret
```
**After**
```assembly
push_pop_elim_test:
	ret
```

**rat_stall**
Partial write to %al followed by full read of %rax. Classic RAT stall. The pass should insert `xorl %eax, %eax` before the mov. %rax is untouched earlier in the block (no parent ref) so the fix is safe. Parent IS read earlier in the block — the upper bits are live, so the pass MUST refuse to insert xor.

**Before**
```assembly
rat_demo:
	movb	$5, %al
	addq	$1, %rax        # reads + writes %rax — the merge stall
	ret
rat_unsafe:
	addq	%rsi, %rax     # uses %rax — upper bits are now live
	movb	$5, %al
	addq	$1, %rax
	ret
```
**After**
```assembly
rat_demo:
	xorl	%eax, %eax
	movb	$5, %al
	incq	%rax
	ret
rat_unsafe:
	addq	%rsi, %rax     # uses %rax — upper bits are now live
	movb	$5, %al
	incq	%rax
	ret
```

**rebind**
A function whose body never touches %r10 or %r11. Two independent chains on %rax — the first one is rebindable.

**Before**
```assembly
chain_test:
	movq	%rdi, %rax     # chain 1 starts (fresh write — does not read %rax)
	addq	%rsi, %rax     # chain 1 use
	imulq	%rdx, %rax     # chain 1 use
	movq	%rax, %rcx     # chain 1 final use (reads %rax)
	movq	%r8,  %rax     # chain 2 starts — chain terminator
	addq	%r9,  %rax     # chain 2 use
	ret
```
**After**
```assembly
chain_test:
	movq	%rdi, %r11
	addq	%rsi, %r11
	movq	%r8,  %rax     # chain 2 starts — chain terminator
	imulq	%rdx, %r11
	movq	%r11, %rcx
	addq	%r9,  %rax     # chain 2 use
	ret
```

**schedule**
Three independent imuls (port 1 only) followed by an independent add (general ALU). The scheduler should hoist the add up so it overlaps with the imul cluster. Same shape, but the trailing add depends on the imul output. Scheduler must NOT swap (RAW dep).

**Before**
```assembly
port1_cluster:
	imulq	%r8,  %rax
	imulq	%r9,  %rcx
	imulq	%r10, %rdx
	addq	%r11, %rbx     # independent — should move up
	ret
port1_dep:
	imulq	%r8, %rax
	addq	%rax, %rbx     # reads %rax — must NOT move up
	ret
```
**After**
```assembly
port1_cluster:
	addq	%r11, %rbx     # independent — should move up
	imulq	%r8,  %rax
	imulq	%r9,  %rcx
	imulq	%r10, %rdx
	ret
port1_dep:
	imulq	%r8, %rax
	addq	%rax, %rbx     # reads %rax — must NOT move up
	ret
```

**stlf**
Store-then-load same width same reg: load deleted entirely Same width, different dst reg: rewrite to reg-reg mov 64-bit store, 32-bit load of same address — the worst kind of STLF stall. Rewrite as %edi -> %eax (reg bypass). 32-bit store, 64-bit load: load reads bytes outside the store. Must NOT rewrite.

**Before**
```assembly
stlf_same_width:
	movq	%rdi, -8(%rsp)
	movq	-8(%rsp), %rdi  # -> deleted
	addq	%rdi, %rax
	ret
stlf_different_reg:
	movq	%rdi, -16(%rsp)
	movq	-16(%rsp), %rax # -> movq %rdi, %rax
	ret
stlf_width_mismatch:
	movq	%rdi, -24(%rsp)
	movl	-24(%rsp), %eax # -> movl %edi, %eax
	ret
stlf_unsafe_wider_load:
	movl	%edi, -32(%rsp)
	movq	-32(%rsp), %rax # must stay
	ret
```
**After**
```assembly
stlf_same_width:
	movq	%rdi, -8(%rsp)
	addq	%rdi, %rax
	ret
stlf_different_reg:
	movq	%rdi, -16(%rsp)
	movq	%rdi, %rax
	ret
stlf_width_mismatch:
	movq	%rdi, -24(%rsp)
	movl	%edi, %eax
	ret
stlf_unsafe_wider_load:
	movl	%edi, -32(%rsp)
	movq	-32(%rsp), %rax # must stay
	ret
```

**strength_reduce**
Each imul writes a different dest register to prevent DCE

**Before**
```assembly
strength_test:
	imulq	$3, %rdi, %rax
	imulq	$5, %rsi, %rbx
	imulq	$9, %rdx, %rcx
	imulq	$8, %r8, %r9
	addq	%rbx, %rax
	addq	%rcx, %rax
	addq	%r9, %rax
	ret
```
**After**
```assembly
strength_test:
	leaq (%rdi,%rdi,2), %rax
	leaq (%rsi,%rsi,4), %rbx
	leaq (%rdx,%rdx,8), %rcx
	leaq (,%r8,8), %r9
	addq	%rbx, %rax
	addq	%rcx, %rax
	addq	%r9, %rax
	ret
```

**stride**
array of int64, stride = 1 element * 8 bytes/elem = 8B/iter struct walk, stride = 8 * 8 = 64 B/iter (one cache line per iter) stride = 64 * 8 = 512 B/iter — too sparse, prefetch skipped

**Before**
```assembly
stride_8:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.L8:
	movq	(%rdi,%rcx,8), %r8     # load
	addq	%r8, %rax
	addq	%r8, %rax
	incq	%rcx                    # delta=1
	cmpq	%rsi, %rcx
	jne	.L8
	ret
stride_64:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.L64:
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$8, %rcx                # delta=8
	cmpq	%rsi, %rcx
	jne	.L64
	ret
stride_huge:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.LH:
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$64, %rcx               # delta=64 -> stride 512B
	cmpq	%rsi, %rcx
	jne	.LH
	ret
```
**After**
```assembly
stride_8:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.L8:
	prefetcht0	512(%rdi,%rcx,8)
	movq	(%rdi,%rcx,8), %r8     # load
	addq	%r8, %rax
	addq	%r8, %rax
	incq	%rcx                    # delta=1
	cmpq	%rsi, %rcx
	jne	.L8
	ret
stride_64:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.L64:
	prefetcht0	512(%rdi,%rcx,8)
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$8, %rcx                # delta=8
	cmpq	%rsi, %rcx
	jne	.L64
	ret
stride_huge:
	xorl	%eax, %eax
	xorl	%ecx, %ecx
.LH:
	movq	(%rdi,%rcx,8), %r8
	addq	%r8, %rax
	addq	%r8, %rax
	addq	$64, %rcx               # delta=64 -> stride 512B
	cmpq	%rsi, %rcx
	jne	.LH
	ret
```

**test_fold**
andl already sets ZF/SF; the test is redundant

**Before**
```assembly
test_fold_test:
	andl	$0xff, %edi
	testl	%edi, %edi
	je	.Lzero
	movl	%edi, %eax
	ret
.Lzero:
	xorl	%eax, %eax
	ret
```
**After**
```assembly
test_fold_test:
	andl	$0xff, %edi
	je	.Lzero
	movl	%edi, %eax
	ret
.Lzero:
	xorl	%eax, %eax
	nop
	nop
	nop
	nop
	nop
	ret
```

**uop_compress**
--- mov $0 -> xor (flags dead, then ret) --- --- cmp $0 -> test (always safe) --- --- mov $0 with flags live: must NOT rewrite ---

**Before**
```assembly
uop_test:
	movq	$0, %rax        # -> xorl %eax, %eax
	ret
cmp_test:
	cmpq	$0, %rdi        # -> testq %rdi, %rdi
	je	.Lzero
	movq	$1, %rax        # -> xorl %eax,%eax then... actually $1 not zero, leave alone
	ret
.Lzero:
	movq	$0, %rax        # -> xor (flags dead before ret)
	ret
mov0_unsafe:
	addq	%rdi, %rsi      # sets all 6 flags
	movq	$0, %rax        # downstream uses CF
	jc	.Lcarry         # consumes CF -> mov $0 must stay
	ret
.Lcarry:
	ret
```
**After**
```assembly
uop_test:
	xorl	%eax, %eax
	ret
cmp_test:
	testq	%rdi, %rdi
	je	.Lzero
	movq	$1, %rax        # -> xorl %eax,%eax then... actually $1 not zero, leave alone
	ret
.Lzero:
	xorl	%eax, %eax
	ret
mov0_unsafe:
	addq	%rdi, %rsi      # sets all 6 flags
	movq	$0, %rax        # downstream uses CF
	jc	.Lcarry         # consumes CF -> mov $0 must stay
	ret
.Lcarry:
	ret
```

**vzeroupper**
Uses AVX (vaddps), then calls printf (external @PLT). The pass should inject vzeroupper before the call. Uses AVX, then calls a LOCAL function (also defined in this file). The pass should NOT inject vzeroupper — local callees were already optimized by osm. No AVX use at all — must NOT inject vzeroupper. AVX use comes AFTER the call. Must NOT inject (no AVX state when the call happens).

**Before**
```assembly
avx_to_external:
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	vmovaps	%ymm0, (%rsi)
	call	printf@PLT
	ret
avx_to_local:
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	call	avx_to_external
	ret
no_avx_call:
	movq	%rdi, %rax
	call	printf@PLT
	ret
avx_after_call:
	call	printf@PLT
	vmovaps	(%rdi), %ymm0
	ret
```
**After**
```assembly
avx_to_external:
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	vmovaps	%ymm0, (%rsi)
	vzeroupper
	jmp	printf@PLT
avx_to_local:
	vmovaps	(%rdi), %ymm0
	vaddps	%ymm0, %ymm0, %ymm0
	jmp	avx_to_external
no_avx_call:
	movq	%rdi, %rax
	jmp	printf@PLT
avx_after_call:
	call	printf@PLT
	vmovaps	(%rdi), %ymm0
	ret
```

The optimizer bails on unsafe patterns. The following examples demonstrate where passes explicitly refuse to transform the code.

**neg_cmov**
NEGATIVE: if/else diamond with memory source in the branch. cmov cannot take an immediate operand, so branch_to_cmov MUST NOT fire when one path loads an immediate.

```assembly
neg_cmov_test:
	cmpq	$0, %rdi
	je	.Lelse
	movq	$42, %rax
	jmp	.Lend
.Lelse:
	movq	$99, %rax
.Lend:
	ret
```

**neg_dce**
NEGATIVE: addl writes %eax (32-bit, zeros upper 32 bits). The subsequent movq reads all 64 bits of %rax. DCE MUST NOT delete the addl even though the 32-bit write "kills" only eax — %rax is live at the movq. (In fact, on x86_64, a 32-bit write DOES zero bits 63:32, so the addl IS the full definition of %rax. DCE should keep it.) But this 8-bit write does NOT kill %rax — DCE must not treat movb as killing the full register.

```assembly
neg_dce_test:
	addl	$1, %edi
	movl	%edi, %eax
	movb	$0x42, %cl
	movzbl	%cl, %ecx
	addq	%rcx, %rax
	ret
```

**neg_dep_break**
NEGATIVE: sub %eax,%ebx (different registers) is NOT a dep-breaker. dep_break MUST NOT convert this to xor — it would produce a different result (0 vs eax-ebx).

```assembly
neg_dep_break_test:
	movl	$10, %eax
	movl	$3, %ebx
	subl	%eax, %ebx
	movl	%ebx, %eax
	ret
```

**neg_inc2add**
NEGATIVE: inc followed by jc (which reads CF). inc does NOT modify CF, so CF carries through from before. But inc2add would convert to add which DOES modify CF, potentially changing the jc outcome. MUST NOT fire.

```assembly
neg_inc2add_test:
	incq	%rdi
	jc	.Lcarry
	movq	%rdi, %rax
	ret
.Lcarry:
	xorl	%eax, %eax
	ret
```

**neg_lea_load_fuse**
NEGATIVE: %rcx is live after the load (used by addq). lea_load_fuse MUST NOT fire.

```assembly
neg_lea_load_fuse_test:
	leaq	8(%rdi,%rsi,4), %rcx
	movq	(%rcx), %rax
	addq	%rcx, %rax
	ret
```

**neg_mem_fold**
NEGATIVE: %rcx is still live after the addq (used by movq). mem_fold MUST NOT fold because %rcx would be lost.

```assembly
neg_mem_fold_test:
	movq	(%rdi), %rcx
	addq	%rcx, %rax
	movq	%rcx, %rdx
	ret
```

**neg_movzx_fold**
NEGATIVE: movzbl followed by and $0xff, but flags from the `and` ARE live (je reads ZF). movzx_fold MUST NOT delete the `and` because the caller relies on the flags it sets.

```assembly
neg_movzx_fold_test:
	movzbl	(%rdi), %eax
	andl	$255, %eax
	je	.Lzero
	ret
.Lzero:
	xorl	%eax, %eax
	ret
```

**neg_parallel**
NEGATIVE: function writes to a global via RIP-relative addressing. The purity proof MUST reject this — parallelizing would cause a data race. Call pair that looks parallelizable but callee writes a global

```assembly
writes_global:
	pushq	%rbp
	movq	%rsp, %rbp
	movq	%rdi, global_var(%rip)
	movq	%rdi, %rax
	popq	%rbp
	ret
neg_parallel_test:
	pushq	%rbx
	movq	$10, %rdi
	call	writes_global
	movq	%rax, %rbx
	movq	$20, %rdi
	call	writes_global
	addq	%rbx, %rax
	popq	%rbx
	ret
	.data
global_var:
	.quad	0
```

**neg_rat_stall**
NEGATIVE: cmpb writes flags but does NOT write %dl. rat_stall MUST NOT insert xorl %edx,%edx before cmpb because cmp is read-only on its register operands — zeroing %edx would destroy the value being compared.

```assembly
neg_rat_stall_test:
	movq	$32, %rdx
	cmpb	$32, %dl
	je	.Lmatch
	movq	$0, %rax
	ret
.Lmatch:
	movq	$1, %rax
	ret
```

**neg_rebind**
NEGATIVE: %rcx is used as a shift count via %cl. The rebinder MUST NOT rename the %rcx chain to another register because shift instructions hardcode %cl as the count register. If rebound to %r11, "shlq %r11b, %rdx" would fail at assembly time.

```assembly
neg_rebind_test:
	movq	$3, %rcx
	shlq	%cl, %rdx
	movq	%rdx, %rax
	ret
```

**neg_stlf**
NEGATIVE: store 32-bit, load 64-bit from same address. STLF bypass can only replace load with register copy when the store width >= load width. Here store is NARROWER than load, so bypass MUST NOT fire (upper 32 bits come from memory, not from the stored register).

```assembly
neg_stlf_test:
	movl	%edi, 8(%rsp)
	movq	8(%rsp), %rax
	ret
```

**neg_strength_reduce**
NEGATIVE: imul $3 but flags ARE live (jge reads OF+SF from imul). strength_reduce MUST NOT fire here — lea doesn't set flags.

```assembly
neg_strength_test:
	imulq	$3, %rdi, %rax
	jge	.Ltarget
	movq	$0, %rax
.Ltarget:
	ret
```

**neg_tail_call**
NEGATIVE: function pushes %rbx onto the stack. tail_call MUST NOT convert `call foo; ret` to `jmp foo` because the stack has unpopped data — the callee would return to the wrong address. The function must pop %rbx before returning.

```assembly
neg_tail_call_test:
	pushq	%rbx
	movq	%rdi, %rbx
	call	external_func
	addq	%rbx, %rax
	popq	%rbx
	ret
```

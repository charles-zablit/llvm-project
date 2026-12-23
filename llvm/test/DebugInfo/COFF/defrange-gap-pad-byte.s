# RUN: llvm-mc -filetype=obj -triple=x86_64-windows-msvc %s -o %t.obj
# RUN: llvm-readobj --codeview %t.obj | FileCheck %s

# The gap of the def range starts at offset 0xfc. As the first byte of the gap,
# 0xfc looks like the LF_PAD12 that pads type records, and the reader must still
# take it for the start of a gap.

# CHECK:      DefRangeFramePointerRelSym {
# CHECK:        LocalVariableAddrRange {
# CHECK:          Range: 0x100
# CHECK-NEXT:   }
# CHECK-NEXT:   LocalVariableAddrGap [
# CHECK-NEXT:     GapStartOffset: 0xFC
# CHECK-NEXT:     Range: 0x2
# CHECK-NEXT:   ]

	.text
f:
.Lbegin:
	.fill	0xfc, 1, 0x90
.Lgap_begin:
	nop
	nop
.Lgap_end:
	nop
	nop
.Lend:
	retq
	.section	.debug$S,"dr"
	.p2align	2
	.long	4
	.long	241
	.long	.Lsub_end-.Lsub_begin
.Lsub_begin:
	.short	.Llocal_end-.Llocal_begin
.Llocal_begin:
	.short	4414
	.long	116
	.short	0
	.asciz	"x"
	.p2align	2
.Llocal_end:
	.cv_def_range	 .Lbegin .Lgap_begin .Lgap_end .Lend, frame_ptr_rel, 136
	.p2align	2
.Lsub_end:

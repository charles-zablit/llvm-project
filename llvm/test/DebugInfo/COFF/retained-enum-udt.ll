; RUN: llc < %s -filetype=obj | llvm-readobj - --codeview | FileCheck %s

; A retained enum gets an S_UDT, as a retained struct does: link.exe leaves out
; of the PDB the type records that no symbol refers to.

; C source to regenerate:
; $ cat t.c
; struct S { int x; };
; enum E { A, B };
; $ clang -S -emit-llvm -g -gcodeview -fno-eliminate-unused-debug-types \
;     -target x86_64-windows-msvc t.c

; CHECK:      Enum ([[E:0x[0-9A-F]+]]) {
; CHECK-NEXT:   TypeLeafKind: LF_ENUM (0x1507)
; CHECK-NEXT:   NumEnumerators: 2
; CHECK:        Name: E
; CHECK:      UDTSym {
; CHECK-NEXT:   Kind: S_UDT (0x1108)
; CHECK-NEXT:   Type: S (0x{{[0-9A-F]+}})
; CHECK-NEXT:   UDTName: S
; CHECK-NEXT: }
; CHECK-NEXT: UDTSym {
; CHECK-NEXT:   Kind: S_UDT (0x1108)
; CHECK-NEXT:   Type: E ([[E]])
; CHECK-NEXT:   UDTName: E
; CHECK-NEXT: }

target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-windows-msvc19.51.36257"

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!12, !13}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "clang", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug, enums: !2, retainedTypes: !8, splitDebugInlining: false, nameTableKind: None)
!1 = !DIFile(filename: "t.c", directory: "C:\\src")
!2 = !{!3}
!3 = !DICompositeType(tag: DW_TAG_enumeration_type, name: "E", file: !1, line: 2, baseType: !4, size: 32, elements: !5)
!4 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!5 = !{!6, !7}
!6 = !DIEnumerator(name: "A", value: 0)
!7 = !DIEnumerator(name: "B", value: 1)
!8 = !{!9, !3}
!9 = distinct !DICompositeType(tag: DW_TAG_structure_type, name: "S", file: !1, line: 1, size: 32, elements: !10)
!10 = !{!11}
!11 = !DIDerivedType(tag: DW_TAG_member, name: "x", scope: !9, file: !1, line: 1, baseType: !4, size: 32)
!12 = !{i32 2, !"CodeView", i32 1}
!13 = !{i32 2, !"Debug Info Version", i32 3}

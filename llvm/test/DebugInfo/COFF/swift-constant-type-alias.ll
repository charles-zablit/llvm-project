; RUN: llc -filetype=obj < %s | llvm-readobj --codeview - | FileCheck %s

; A Swift local whose value is a constant becomes an S_CONSTANT, whose type is
; the one the type alias of the local aliases. Like an S_LOCAL, the S_CONSTANT
; is followed by an S_ENVBLOCK that names the alias.

; CHECK:      ConstantSym {
; CHECK-NEXT:   Kind: S_CONSTANT (0x1107)
; CHECK-NEXT:   Type: {{.*}}
; CHECK-NEXT:   Value: 42
; CHECK-NEXT:   Name: x
; CHECK-NEXT: }
; CHECK-NEXT: EnvBlockSym {
; CHECK-NEXT:   Kind: S_ENVBLOCK (0x113D)
; CHECK-NEXT:   Entries [
; CHECK-NEXT:     type-alias
; CHECK-NEXT:     $s1a5AliasaD
; CHECK-NEXT:   ]
; CHECK-NEXT: }

source_filename = "t.swift"
target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-windows-msvc"

define void @"$s1a1fyyF"() !dbg !6 {
entry:
    #dbg_value(i64 42, !10, !DIExpression(), !13)
  ret void, !dbg !13
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3, !4}

!0 = distinct !DICompileUnit(language: DW_LANG_Swift, file: !1, producer: "Swift", isOptimized: false, runtimeVersion: 6, emissionKind: FullDebug)
!1 = !DIFile(filename: "t.swift", directory: "C:\\src")
!3 = !{i32 2, !"CodeView", i32 1}
!4 = !{i32 2, !"Debug Info Version", i32 3}
!6 = distinct !DISubprogram(name: "f", linkageName: "$s1a1fyyF", scope: !1, file: !1, line: 1, type: !7, scopeLine: 1, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !9)
!7 = !DISubroutineType(types: !8)
!8 = !{null}
!9 = !{!10}
!10 = !DILocalVariable(name: "x", scope: !6, file: !1, line: 2, type: !11)
!11 = !DIDerivedType(tag: DW_TAG_typedef, name: "$s1a5AliasaD", scope: !1, file: !1, line: 1, baseType: !12)
!12 = !DIBasicType(name: "Int", size: 64, encoding: DW_ATE_signed)
!13 = !DILocation(line: 2, scope: !6)

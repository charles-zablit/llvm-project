; RUN: llc < %s -filetype=obj | llvm-readobj - --codeview | FileCheck %s

; A typedef of void or of a pointer to void gets an S_UDT. One that names a
; pointer to a forward declaration doesn't.
;
; typedef void *HANDLE;
; typedef void VOID_T;
; struct Fwd;
; typedef struct Fwd *FwdPtr;
; HANDLE h;
; VOID_T *v;
; FwdPtr f;

; CHECK:      GlobalData {
; CHECK:        DisplayName: h
; CHECK:      UDTSym {
; CHECK-NEXT:   Kind: S_UDT (0x1108)
; CHECK-NEXT:   Type: void* (0x603)
; CHECK-NEXT:   UDTName: HANDLE
; CHECK-NEXT: }
; CHECK-NEXT: UDTSym {
; CHECK-NEXT:   Kind: S_UDT (0x1108)
; CHECK-NEXT:   Type: void (0x3)
; CHECK-NEXT:   UDTName: VOID_T
; CHECK-NEXT: }
; CHECK-NOT:  UDTName: FwdPtr

target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-windows-msvc19.51.36257"

@h = dso_local global ptr null, align 8, !dbg !0
@v = dso_local global ptr null, align 8, !dbg !5
@f = dso_local global ptr null, align 8, !dbg !10

!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!17, !18}

!0 = !DIGlobalVariableExpression(var: !1, expr: !DIExpression())
!1 = distinct !DIGlobalVariable(name: "h", scope: !2, file: !3, line: 5, type: !15, isLocal: false, isDefinition: true)
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "clang", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug, globals: !4, splitDebugInlining: false, nameTableKind: None)
!3 = !DIFile(filename: "udt-void.c", directory: "C:\\src")
!4 = !{!0, !5, !10}
!5 = !DIGlobalVariableExpression(var: !6, expr: !DIExpression())
!6 = distinct !DIGlobalVariable(name: "v", scope: !2, file: !3, line: 6, type: !8, isLocal: false, isDefinition: true)
!8 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !9, size: 64)
!9 = !DIDerivedType(tag: DW_TAG_typedef, name: "VOID_T", file: !3, line: 2, baseType: null)
!10 = !DIGlobalVariableExpression(var: !11, expr: !DIExpression())
!11 = distinct !DIGlobalVariable(name: "f", scope: !2, file: !3, line: 7, type: !12, isLocal: false, isDefinition: true)
!12 = !DIDerivedType(tag: DW_TAG_typedef, name: "FwdPtr", file: !3, line: 4, baseType: !13)
!13 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !14, size: 64)
!14 = !DICompositeType(tag: DW_TAG_structure_type, name: "Fwd", file: !3, line: 3, flags: DIFlagFwdDecl)
!15 = !DIDerivedType(tag: DW_TAG_typedef, name: "HANDLE", file: !3, line: 1, baseType: !16)
!16 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: null, size: 64)
!17 = !{i32 2, !"CodeView", i32 1}
!18 = !{i32 2, !"Debug Info Version", i32 3}

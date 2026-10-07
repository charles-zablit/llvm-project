; RUN: llc < %s -filetype=obj | llvm-readobj --codeview - | FileCheck %s

; Like DWARF, describe every parameter of an inlined function, as optimized out
; if it has no location, and emit a parameter that only has a constant value as
; an S_CONSTANT.
;
; __attribute__((optnone)) __attribute__((nodebug)) void use(int used) {}
; __attribute__((always_inline)) void f(void *unused1, int used) {
;   use(used);
; }
; int main(int argc, char **argv) {
;   char *undefined;
;   f(undefined, 42);
;   return 0;
; }
;
; $ clang --target=x86_64-windows-msvc -O1 -g -gcodeview -S -emit-llvm

; CHECK:      InlineSiteSym {
; CHECK:        Inlinee: f
; CHECK:      }
; CHECK:      LocalSym {
; CHECK-NEXT:   Kind: S_LOCAL (0x113E)
; CHECK-NEXT:   Type: void* (0x603)
; CHECK-NEXT:   Flags [
; CHECK-NEXT:     IsOptimizedOut
; CHECK-NEXT:     IsParameter
; CHECK-NEXT:   ]
; CHECK-NEXT:   VarName: unused1
; CHECK-NEXT: }
; CHECK:      ConstantSym {
; CHECK-NEXT:   Kind: S_CONSTANT (0x1107)
; CHECK-NEXT:   Type: int (0x74)
; CHECK-NEXT:   Value: 42
; CHECK-NEXT:   Name: used
; CHECK-NEXT: }
; CHECK:      InlineSiteEnd {

source_filename = "inline-params.c"
target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-windows-msvc19.51.36257"

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @use(i32 noundef %used) local_unnamed_addr #0 {
entry:
  %used.addr = alloca i32, align 4
  store i32 %used, ptr %used.addr, align 4
  ret void
}

; Function Attrs: alwaysinline nounwind uwtable
define dso_local void @f(ptr nofree noundef readnone captures(none) %unused1, i32 noundef %used) local_unnamed_addr #1 !dbg !9 {
entry:
    #dbg_value(i32 %used, !16, !DIExpression(), !18)
    #dbg_value(ptr %unused1, !17, !DIExpression(), !18)
  tail call void @use(i32 noundef %used), !dbg !19
  ret void, !dbg !20
}

; Function Attrs: nounwind uwtable
define dso_local noundef i32 @main(i32 noundef %argc, ptr nofree noundef readnone captures(none) %argv) local_unnamed_addr #2 !dbg !21 {
entry:
    #dbg_value(ptr %argv, !28, !DIExpression(), !31)
    #dbg_value(i32 %argc, !29, !DIExpression(), !31)
    #dbg_value(i32 42, !16, !DIExpression(), !32)
    #dbg_value(ptr undef, !17, !DIExpression(), !32)
  tail call void @use(i32 noundef 42), !dbg !34
  ret i32 0, !dbg !35
}

attributes #0 = { noinline nounwind optnone uwtable "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { alwaysinline nounwind uwtable "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #2 = { nounwind uwtable "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3, !4, !5, !6, !7}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "clang", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug, splitDebugInlining: false, nameTableKind: None)
!1 = !DIFile(filename: "inline-params.c", directory: "C:\\src")
!2 = !{i32 2, !"CodeView", i32 1}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = !{i32 8, !"PIC Level", i32 2}
!5 = !{i32 7, !"uwtable", i32 2}
!6 = !{i32 1, !"MaxTLSAlign", i32 65536}
!7 = !{i32 7, !"debug-info-assignment-tracking", i1 true}
!9 = distinct !DISubprogram(name: "f", scope: !10, file: !10, line: 3, type: !11, scopeLine: 3, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !15)
!10 = !DIFile(filename: "inline-params.c", directory: "C:\\src")
!11 = !DISubroutineType(types: !12)
!12 = !{null, !13, !14}
!13 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: null, size: 64)
!14 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!15 = !{!16, !17}
!16 = !DILocalVariable(name: "used", arg: 2, scope: !9, file: !10, line: 3, type: !14)
!17 = !DILocalVariable(name: "unused1", arg: 1, scope: !9, file: !10, line: 3, type: !13)
!18 = !DILocation(line: 0, scope: !9)
!19 = !DILocation(line: 4, scope: !9)
!20 = !DILocation(line: 5, scope: !9)
!21 = distinct !DISubprogram(name: "main", scope: !10, file: !10, line: 7, type: !22, scopeLine: 7, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !27)
!22 = !DISubroutineType(types: !23)
!23 = !{!14, !14, !24}
!24 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !25, size: 64)
!25 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !26, size: 64)
!26 = !DIBasicType(name: "char", size: 8, encoding: DW_ATE_signed_char)
!27 = !{!28, !29, !30}
!28 = !DILocalVariable(name: "argv", arg: 2, scope: !21, file: !10, line: 7, type: !24)
!29 = !DILocalVariable(name: "argc", arg: 1, scope: !21, file: !10, line: 7, type: !14)
!30 = !DILocalVariable(name: "undefined", scope: !21, file: !10, line: 8, type: !25)
!31 = !DILocation(line: 0, scope: !21)
!32 = distinct !DILocation(line: 0, scope: !9, inlinedAt: !33)
!33 = distinct !DILocation(line: 9, scope: !21)
!34 = distinct !DILocation(line: 4, scope: !9, inlinedAt: !33)
!35 = !DILocation(line: 10, scope: !21)

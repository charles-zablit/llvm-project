// RUN: %clang_cc1 -emit-llvm -triple x86_64-windows-msvc -std=c++17 %s -o - -w \
// RUN:   -debug-info-kind=limited -gcodeview -gsimple-template-names=simple \
// RUN:   | FileCheck %s --implicit-check-not=DIFlagNameIsSimplified

// CodeView has no records for template arguments, so names keep them even with
// -gsimple-template-names.

template <typename T> struct t1 {};
template <typename T> void f1() {}
template <typename T> using a1 = t1<T>;

void use() {
  t1<int> v1;
  a1<char> v2;
  f1<int>();
}

// CHECK-DAG: !DICompositeType(tag: DW_TAG_structure_type, name: "t1<int>"
// CHECK-DAG: !DICompositeType(tag: DW_TAG_structure_type, name: "t1<char>"
// CHECK-DAG: !DISubprogram(name: "f1<int>"

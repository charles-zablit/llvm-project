// clang-format off
// REQUIRES: lld

// A forward reference without a definition in the PDB has no size, while one
// with a definition takes the size of the definition.
// RUN: %build --nodefaultlib --compiler=clang-cl --arch=64 -o %t.exe -- %s
// RUN: lldb-test symbols %t.exe | FileCheck %s

struct Incomplete;
Incomplete *IP;

struct Complete {
  int x;
};
Complete C;

int main() { return 0; }

// CHECK-DAG: Type{{.*}} , name = "Incomplete", compiler_type = {{.*}} struct Incomplete
// CHECK-DAG: Type{{.*}} , name = "Complete", size = 4, decl = forward-ref-size.cpp:12, compiler_type = {{.*}} struct Complete {

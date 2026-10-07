// clang-format off
// REQUIRES: lld, x86

// RUN: %clang_cl --target=x86_64-windows-msvc -Od -GS- -std:c++20 -Z7 -c /Fo%t.obj -- %s
// RUN: lld-link -debug:full -nodefaultlib -entry:main %t.obj -out:%t.exe -pdb:%t.pdb
// RUN: lldb-test symbols --dump-ast %t.exe | FileCheck %s --check-prefix=AST
// RUN: lldb-test symbols --dump-clang-ast %t.exe | FileCheck %s

class Foo {
public:
  void fun() {
    auto f = [this]() {
      int c = a;
      int d = b;
      return a + b;
    };
    f();
    int local = 42;
    auto g = [=]() mutable {
      return local + 1;
    };
    g();
  }

private:
  int a = 1;
  int b = 2;
};

int main() {
  Foo f;
  f.fun();
  return 0;
}

// The lambdas are declared in Foo::fun, as with DWARF, so the AST dump of the
// translation unit doesn't show them.
// AST:      class Foo {
// AST-NEXT:     void fun();
// AST-NEXT:     int a;
// AST-NEXT:     int b;
// AST-NEXT: };

// CHECK:      CXXRecordDecl {{.*}} class <lambda_1> definition
// CHECK:      CXXMethodDecl {{.*}} operator() 'int () const'
// CHECK-NEXT:   AsmLabelAttr
// CHECK-NEXT: FieldDecl {{.*}} __this 'Foo *'
// CHECK:      CXXRecordDecl {{.*}} class <lambda_2> definition
// CHECK:      CXXMethodDecl {{.*}} operator() 'int ()'
// CHECK-NEXT:   AsmLabelAttr
// CHECK-NEXT: FieldDecl {{.*}} local 'int'

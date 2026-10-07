// clang-format off
// REQUIRES: msvc

// RUN: %build --compiler=msvc --nodefaultlib --std c++20 -o %t.exe -- %s
// RUN: lldb-test symbols --dump-ast %t.exe | FileCheck %s --check-prefix=AST
// RUN: lldb-test symbols --dump-clang-ast %t.exe | FileCheck %s --check-prefix=LAMBDA1
// RUN: lldb-test symbols --dump-clang-ast %t.exe | FileCheck %s --check-prefix=LAMBDA2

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

// MSVC orders the lambdas differently and adds more members than clang.
// LAMBDA1: CXXRecordDecl {{.*}} class <lambda_1> definition
// LAMBDA1: CXXMethodDecl {{.*}} operator() 'int () const'
// LAMBDA1: FieldDecl {{.*}} __this 'Foo *'

// LAMBDA2: CXXRecordDecl {{.*}} class <lambda_2> definition
// LAMBDA2: CXXMethodDecl {{.*}} operator() 'int ()'
// LAMBDA2: FieldDecl {{.*}} local 'int'

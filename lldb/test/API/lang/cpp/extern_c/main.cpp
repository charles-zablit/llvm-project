#include <stdio.h>
#include <stdint.h>

extern "C"
{
   int foo();
};

int foo()
{
  // With PDB, an extern "C" function only has the name of its public symbol.
  puts("foo"); //% self.expect("image lookup -va $pc",
  //%   substrs=([' name = "foo"'] if self.getDebugInfo() == "pdb" else
  //%            [' name = "::foo()"', ' mangled = "foo"']))
  return 2;
}

int main(int argc, char const *argv[]) {
  foo();
  return 0; //% self.expect("expression -- foo()", substrs = ['2'])
}

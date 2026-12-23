
"""
Test that a C++ class is visible in Swift.
"""
from lldbsuite.test.lldbtest import *
from lldbsuite.test.decorators import *


class TestSwiftForwardInteropVariadicTemplateTypes(TestBase):

    @swiftClangImporterTest
    @skipEmbeddedSwiftOnWindows
    def test(self):
        # Without the Clang importer, lldb imports the Clang types that it
        # rebuilt from the PDB into the expression context, and the
        # specializations of the variadic Tuple clash there ("template parameter
        # lists have a different number of parameters (1 vs 2)"), so pair and
        # variadic have no type.
        if (
            self.getDebugInfo() == "pdb"
            and self.getSwiftModuleImporterVariant() == "noclang"
        ):
            self.skipTest("the PDB Tuple specializations clash without ClangImporter")
        self.build()
        
        _, _, _, _= lldbutil.run_to_source_breakpoint(
            self, 'Set breakpoint here', lldb.SBFileSpec('main.swift'))

        self.expect('frame var pair', substrs=['Pair', 'Tuple<OtherCxxClass>', '_t', 
            'v = false', '_t', 'a1', '10', 'a2', '20', 'a3', '30'])
        self.expect('expr pair', substrs=['Pair', 'Tuple<OtherCxxClass>', '_t',
                                          'v = false', '_t', 'a1', '10', 'a2', '20', 'a3', '30'])

        self.expect('frame var variadic', substrs=['Tuple<OtherCxxClass, CxxClass>', '_t', 
           'a1', '10', 'a2', '20', 'a3', '30', 'v = false']) 

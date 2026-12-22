//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_SYMBOLFILE_NATIVEPDB_PDBASTBUILDERSWIFT_H
#define LLDB_SOURCE_PLUGINS_SYMBOLFILE_NATIVEPDB_PDBASTBUILDERSWIFT_H

#include "PdbAstBuilder.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Error.h"

namespace llvm::codeview {
class ClassRecord;
}

namespace llvm::pdb {
class TpiStream;
}

namespace lldb_private {

class TypeSystemSwiftTypeRef;

namespace npdb {

class SymbolFileNativePDB;

class PdbAstBuilderSwift
    : public llvm::RTTIExtends<PdbAstBuilderSwift, PdbAstBuilder> {
public:
  // LLVM RTTI support
  static char ID;

  PdbAstBuilderSwift(TypeSystemSwiftTypeRef &swift_ts);

  CompilerDecl GetOrCreateDeclForUid(PdbSymUid uid) override { return {}; }
  CompilerDeclContext GetOrCreateDeclContextForUid(PdbSymUid uid) override {
    return {};
  }
  CompilerDeclContext GetParentDeclContext(PdbSymUid uid) override {
    return {};
  }

  void EnsureFunction(PdbCompilandSymId func_id) override {}
  void EnsureInlinedFunction(PdbCompilandSymId inlinesite_id) override {}
  void EnsureBlock(PdbCompilandSymId block_id) override {}
  void EnsureVariable(PdbCompilandSymId scope_id,
                      PdbCompilandSymId var_id) override {}
  void EnsureVariable(PdbGlobalSymId var_id) override {}

  CompilerType GetOrCreateType(PdbTypeSymId type) override;
  CompilerType GetOrCreateTypedefType(PdbGlobalSymId id) override {
    return {};
  }
  bool CompleteType(CompilerType ct) override { return true; }

  void ParseDeclsForContext(CompilerDeclContext context) override {}

  CompilerDeclContext FindNamespaceDecl(CompilerDeclContext parent_ctx,
                                        llvm::StringRef name) override {
    return {};
  }

  /// CodeView qualifies a global with its module (`a::x`), and lldb names
  /// Swift globals by their base name, as DWARFASTParserSwift does.
  std::string GetQualifiedName(llvm::StringRef name) override {
    llvm::StringRef base = name.rsplit("::").second;
    return (base.empty() ? name : base).str();
  }

  /// DWARF gives Swift globals no linkage name, and lldb would show the
  /// demangled public symbol as their name.
  bool HasMangledGlobalVariableNames() override { return false; }

  /// The type of the Swift function `mangled_name`, as DWARFASTParserSwift
  /// gives it.
  CompilerType
  GetFunctionTypeFromMangledName(llvm::StringRef mangled_name) override;

  /// Makes a Swift type alias of the S_UDT named by the mangled name of the
  /// alias, named like DWARFASTParserSwift names it: by the mangled name of the
  /// aliased type, which TypeSystemSwiftTypeRef::ResolveTypeAlias desugars to.
  lldb::TypeSP CreateTypedef(PdbGlobalSymId id, llvm::StringRef name,
                             lldb::TypeSP target_type) override;

  /// The TypePayloadSwift of `ct`, from the annotations that IRGen gives the
  /// type, as DWARFASTParserSwift reads them, and whether `type` is the
  /// fixed-size buffer of a global.
  Type::Payload GetTypePayload(PdbTypeSymId type, CompilerType ct) override;

  void Dump(Stream &stream, llvm::StringRef filter, bool show_color) override;

  bool
  ParseImportedModules(PdbCompilandId cu_id,
                       std::vector<SourceModule> &imported_modules) override;

  std::vector<CompilerContext>
  GetCompilerContextForUID(PdbCompilandSymId id) override;

  /// The Clang modules of a type that Swift imports from Clang, which CodeView
  /// gives the Swift record of the type as its scopes (`CModule::Point`), as
  /// DWARF gives it DW_TAG_module parents.
  std::vector<CompilerContext>
  GetCompilerContextForType(PdbTypeSymId id) override;

  /// To avoid issues with uniquing, bound generics are emitted as follows in DWARF:
  /// - A sized outer structure with no name or identifier
  /// - A sizeless inner structure with the mangled name as the name and no identifier.
  /// The latter is an unnamed member of the former.
  /// CodeView deviates in two major ways:
  /// - Unnamed types are emitted as module name + `::<unnamed-tag>` instead of having an empty name.
  /// - Unnamed forward declared members are dropped entirely. To get around this, we name
  ///   the member with the mangled name of the inner type, since this is illegal in a
  ///   user-written type. See https://github.com/swiftlang/swift/issues/87093
  /// This function returns:
  /// - an error if deserialization fails while checking.
  /// - an empty string if `cr` is not shaped like a bound generic.
  /// - the mangled name of the inner type if `cr` is shaped like a bound generic.
  static llvm::Expected<llvm::StringRef>
  MaybeUnwrapBoundGeneric(const llvm::codeview::ClassRecord &cr,
                          llvm::pdb::TpiStream &tpi);

  /// Whether `type` is a Swift type, judged by its mangled name.
  static bool IsSwiftType(PdbTypeSymId type, llvm::pdb::TpiStream &tpi);

private:
  SymbolFileNativePDB *GetSymbolFile();
  CompilerType CreateType(PdbTypeSymId type, llvm::pdb::TpiStream &tpi);

  TypeSystemSwiftTypeRef &m_swift_ts;
  llvm::DenseMap<lldb::user_id_t, CompilerType> m_uid_to_type;
};

} // namespace npdb
} // namespace lldb_private

#endif // LLDB_SOURCE_PLUGINS_SYMBOLFILE_NATIVEPDB_PDBASTBUILDERSWIFT_H

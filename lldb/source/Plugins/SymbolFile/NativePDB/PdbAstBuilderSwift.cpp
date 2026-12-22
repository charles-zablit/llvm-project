//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PdbAstBuilderSwift.h"

#include "PdbUtil.h"
#include "SymbolFileNativePDB.h"

#include "Plugins/LanguageRuntime/Swift/SwiftLanguageRuntime.h"
#include "Plugins/TypeSystem/Swift/SwiftDemangle.h"
#include "Plugins/TypeSystem/Swift/TypeSystemSwiftTypeRef.h"
#include "lldb/Core/Module.h"
#include "lldb/Symbol/ObjectFile.h"
#include "lldb/Utility/LLDBAssert.h"
#include "lldb/Utility/LLDBLog.h"
#include "lldb/Utility/Log.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/DebugInfo/CodeView/CVTypeVisitor.h"
#include "llvm/DebugInfo/CodeView/SymbolDeserializer.h"
#include "llvm/DebugInfo/CodeView/SymbolRecordHelpers.h"
#include "llvm/DebugInfo/CodeView/TypeDeserializer.h"
#include "llvm/DebugInfo/CodeView/TypeVisitorCallbacks.h"
#include "llvm/DebugInfo/PDB/Native/TpiStream.h"
#include "llvm/Support/ErrorHandling.h"

#include "swift/Demangling/Demangle.h"

using namespace lldb_private;
using namespace lldb_private::npdb;
using namespace llvm::codeview;
using namespace llvm::pdb;

namespace {
/// Fills `mangled_name` if `cr` is shaped like a bound generic.
struct BoundGenericVisitor : public TypeVisitorCallbacks {
  TpiStream &tpi;
  llvm::StringRef outer_prefix;
  llvm::StringRef mangled_name;
  bool seen = false;

  BoundGenericVisitor(TpiStream &tpi, llvm::StringRef outer_prefix)
      : tpi(tpi), outer_prefix(outer_prefix) {}

  llvm::Error visitKnownMember(CVMemberRecord &,
                               DataMemberRecord &member) override {
    if (seen) {
      // More than one member = doesn't match the pattern.
      mangled_name = {};
      return llvm::Error::success();
    }
    seen = true;
    CVType inner_cvt = tpi.getType(member.Type);
    if (!llvm::is_contained({LF_STRUCTURE, LF_CLASS}, inner_cvt.kind()))
      return llvm::Error::success();
    ClassRecord inner;
    if (llvm::Error err =
            TypeDeserializer::deserializeAs<ClassRecord>(inner_cvt, inner))
      return err;
    llvm::StringRef inner_mangled = inner.Name;
    if (!inner_mangled.consume_front(outer_prefix) ||
        inner_mangled != member.Name ||
        !swift::Demangle::isSwiftSymbol(member.Name))
      return llvm::Error::success();
    mangled_name = member.Name;
    return llvm::Error::success();
  }
};
} // namespace

llvm::Expected<llvm::StringRef>
PdbAstBuilderSwift::MaybeUnwrapBoundGeneric(const ClassRecord &cr,
                                            TpiStream &tpi) {
  if (!cr.Name.ends_with("::<unnamed-tag>") || cr.FieldList.isNoneType())
    return llvm::StringRef();

  CVType field_list_cvt = tpi.getType(cr.FieldList);
  if (field_list_cvt.kind() != LF_FIELDLIST)
    return llvm::StringRef();

  FieldListRecord field_list;
  if (llvm::Error err = TypeDeserializer::deserializeAs<FieldListRecord>(
          field_list_cvt, field_list))
    return std::move(err);

  llvm::StringRef outer_prefix =
      cr.Name.drop_back(llvm::StringRef("<unnamed-tag>").size());
  BoundGenericVisitor visitor(tpi, outer_prefix);
  if (llvm::Error err = visitMemberRecordStream(field_list.Data, visitor))
    return std::move(err);

  return visitor.mangled_name;
}

namespace {
/// Finds the type of the `contents` member of a `$swift.fixedbuffer`.
struct FixedBufferVisitor : public TypeVisitorCallbacks {
  std::optional<TypeIndex> contents;

  llvm::Error visitKnownMember(CVMemberRecord &,
                               DataMemberRecord &member) override {
    if (member.Name == "contents")
      contents = member.Type;
    return llvm::Error::success();
  }
};
} // namespace

/// IRGen stores a global that it can't lay out statically, like one of an
/// opaque or resilient type, in a fixed-size buffer, and gives it the type
/// `$swift.fixedbuffer`: a struct with the type of the value as its member
/// `contents`. Returns that type if `cr` is such a struct.
static std::optional<TypeIndex> GetFixedBufferContents(const ClassRecord &cr,
                                                       TpiStream &tpi) {
  if (cr.hasUniqueName() || cr.Name != "$swift.fixedbuffer" ||
      cr.FieldList.isNoneType())
    return std::nullopt;
  CVType field_list_cvt = tpi.getType(cr.FieldList);
  if (field_list_cvt.kind() != LF_FIELDLIST)
    return std::nullopt;
  FieldListRecord field_list;
  FixedBufferVisitor visitor;
  if (llvm::Error err = TypeDeserializer::deserializeAs<FieldListRecord>(
          field_list_cvt, field_list)) {
    llvm::consumeError(std::move(err));
    return std::nullopt;
  }
  if (llvm::Error err = visitMemberRecordStream(field_list.Data, visitor)) {
    llvm::consumeError(std::move(err));
    return std::nullopt;
  }
  return visitor.contents;
}

static std::optional<TypeIndex> GetFixedBufferContents(PdbTypeSymId type,
                                                       TpiStream &tpi) {
  if (type.index.isSimple())
    return std::nullopt;
  CVType cvt = tpi.getType(type.index);
  if (!llvm::is_contained({LF_STRUCTURE, LF_CLASS}, cvt.kind()))
    return std::nullopt;
  ClassRecord cr;
  if (llvm::Error err = TypeDeserializer::deserializeAs<ClassRecord>(cvt, cr)) {
    llvm::consumeError(std::move(err));
    return std::nullopt;
  }
  return GetFixedBufferContents(cr, tpi);
}

// The definition of a type such as `$sxD` lacks the unique name of its forward
// declaration and is named by its mangled name, which CodeView qualifies with
// the enclosing types (`a::Outer::$s1a5OuterV5InnerVyx_GD`).
static llvm::StringRef GetMangledRecordName(llvm::StringRef name) {
  llvm::StringRef base = name.rsplit("::").second;
  if (base.empty())
    base = name;
  // `$swift.fixedbuffer` looks like a mangled name, and the demangler traps on
  // it.
  if (base.starts_with("$swift."))
    return {};
  return swift::Demangle::isSwiftSymbol(base) ? base : llvm::StringRef();
}

bool PdbAstBuilderSwift::IsSwiftType(PdbTypeSymId type, TpiStream &tpi) {
  TypeIndex ti = type.index;
  if (ti.isSimple())
    return false;
  CVType cvt = tpi.getType(ti);
  // Follow LF_MODIFIER to the underlying type.
  if (cvt.kind() == LF_MODIFIER) {
    ModifierRecord mfr;
    llvm::cantFail(TypeDeserializer::deserializeAs<ModifierRecord>(cvt, mfr));
    return IsSwiftType(PdbTypeSymId(mfr.ModifiedType, false), tpi);
  }
  if (cvt.kind() == LF_ENUM) {
    EnumRecord er;
    if (llvm::Error err =
            TypeDeserializer::deserializeAs<EnumRecord>(cvt, er)) {
      LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), std::move(err),
                     "Failed to deserialize EnumRecord: {0}");
      return false;
    }
    return er.hasUniqueName() && swift::Demangle::isSwiftSymbol(er.UniqueName);
  }
  if (!llvm::is_contained({LF_STRUCTURE, LF_CLASS}, cvt.kind()))
    return false;
  ClassRecord cr;
  llvm::cantFail(TypeDeserializer::deserializeAs<ClassRecord>(cvt, cr));
  if (cr.hasUniqueName())
    return swift::Demangle::isSwiftSymbol(cr.UniqueName);
  if (!GetMangledRecordName(cr.Name).empty() ||
      GetFixedBufferContents(cr, tpi))
    return true;
  auto unwrapped = MaybeUnwrapBoundGeneric(cr, tpi);
  // Deserialization failed.
  if (!unwrapped) {
    LLDB_LOG_ERROR(
        GetLog(LLDBLog::Symbols), unwrapped.takeError(),
        "Deserialization failure while checking for Swift bound generic: {0}");
    return false;
  }
  // Doesn't match the shape.
  return !unwrapped->empty();
}

char PdbAstBuilderSwift::ID;

PdbAstBuilderSwift::PdbAstBuilderSwift(TypeSystemSwiftTypeRef &swift_ts)
    : m_swift_ts(swift_ts) {}

CompilerType PdbAstBuilderSwift::CreateType(PdbTypeSymId type,
                                            TpiStream &tpi) {
  if (type.index.isSimple())
    return {};

  CVType cvt = tpi.getType(type.index);

  llvm::StringRef decorated;
  switch (cvt.kind()) {
  case LF_STRUCTURE:
  case LF_CLASS: {
    ClassRecord cr;
    if (auto err = TypeDeserializer::deserializeAs<ClassRecord>(cvt, cr)) {
      LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), std::move(err),
                     "Failed to deserialize ClassRecord: {0}");
      return {};
    }
    // Like DWARFASTParserSwift, give a global in a fixed-size buffer the type
    // of its value. GetTypePayload says it is in a buffer.
    if (std::optional<TypeIndex> contents = GetFixedBufferContents(cr, tpi))
      return GetOrCreateType(PdbTypeSymId(*contents, false));
    if (cr.hasUniqueName()) {
      decorated = cr.UniqueName;
    } else if (llvm::StringRef name = GetMangledRecordName(cr.Name);
               !name.empty()) {
      decorated = name;
    } else {
      auto unwrapped = MaybeUnwrapBoundGeneric(cr, tpi);
      if (!unwrapped) {
        LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), unwrapped.takeError(),
                       "Deserialization failure while checking for Swift bound generic: {0}");
        return {};
      }
      if (unwrapped->empty())
        return {};
      decorated = *unwrapped;
    }
    break;
  }
  case LF_ENUM: {
    EnumRecord er;
    if (auto err = TypeDeserializer::deserializeAs<EnumRecord>(cvt, er)) {
      LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), std::move(err),
                     "Failed to deserialize EnumRecord: {0}");
      return {};
    }
    if (!er.hasUniqueName())
      return {};
    decorated = er.UniqueName;
    break;
  }
  case LF_MODIFIER: {
    ModifierRecord mfr;
    if (auto err = TypeDeserializer::deserializeAs<ModifierRecord>(cvt, mfr)) {
      LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), std::move(err),
                     "Failed to deserialize ModifierRecord: {0}");
      return {};
    }
    return GetOrCreateType(PdbTypeSymId(mfr.ModifiedType, false));
  }
  default:
    return {};
  }

  if (!swift::Demangle::isSwiftSymbol(decorated))
    return {};

  return m_swift_ts.GetTypeFromMangledTypename(ConstString(decorated));
}

SymbolFileNativePDB *PdbAstBuilderSwift::GetSymbolFile() {
  SymbolFile *sym_file = m_swift_ts.GetSymbolFile();
  auto *pdb = sym_file ? llvm::dyn_cast<SymbolFileNativePDB>(
                             sym_file->GetBackingSymbolFile())
                       : nullptr;
  lldbassert(pdb &&
             "PdbAstBuilderSwift called from outside NativePDB context.");
  return pdb;
}

CompilerType PdbAstBuilderSwift::GetOrCreateType(PdbTypeSymId type) {
  if (type.index.isNoneType())
    return {};

  lldb::user_id_t uid = toOpaqueUid(type);
  if (auto iter = m_uid_to_type.find(uid); iter != m_uid_to_type.end())
    return iter->second;

  SymbolFileNativePDB *pdb = GetSymbolFile();
  if (!pdb)
    return {};
  PdbIndex &index = pdb->GetIndex();
  PdbTypeSymId best_type = GetBestPossibleDecl(type, index.tpi());

  CompilerType ct = best_type.index == type.index
                        ? CreateType(type, index.tpi())
                        : GetOrCreateType(best_type);
  if (ct)
    m_uid_to_type[uid] = ct;
  return ct;
}

CompilerType PdbAstBuilderSwift::GetFunctionTypeFromMangledName(
    llvm::StringRef mangled_name) {
  if (!swift::Demangle::isSwiftSymbol(mangled_name))
    return {};
  // TypeSystemSwiftTypeRef::GetFunctionTypeFromMangledSymbol can't be called
  // from here: lldb-server links NativePDB without the Swift type system.
  swift::Demangle::Demangler dem;
  swift::Demangle::NodePointer type =
      swift_demangle::GetFunctionTypeFromMangledSymbol(dem, mangled_name);
  if (!type)
    return {};
  auto mangling = swift_demangle::GetMangledName(
      dem, type, SwiftLanguageRuntime::GetManglingFlavor(mangled_name));
  if (!mangling.isSuccess())
    return {};
  return m_swift_ts.GetTypeFromMangledTypename(ConstString(mangling.result()));
}

lldb::TypeSP PdbAstBuilderSwift::CreateTypedef(PdbGlobalSymId id,
                                               llvm::StringRef name,
                                               lldb::TypeSP target_type) {
  if (!target_type || !swift::Demangle::isSwiftSymbol(name))
    return nullptr;
  SymbolFileNativePDB *pdb = GetSymbolFile();
  if (!pdb)
    return nullptr;
  CompilerType alias = m_swift_ts.GetTypeFromMangledTypename(ConstString(name));
  ConstString target_name =
      target_type->GetForwardCompilerType().GetMangledTypeName();
  if (!alias || !target_name)
    return nullptr;
  Declaration decl;
  return pdb->MakeType(
      toOpaqueUid(id), target_name,
      llvm::expectedToOptional(target_type->GetByteSize(nullptr)), nullptr,
      LLDB_INVALID_UID, Type::eEncodingIsUID, decl, alias,
      Type::ResolveState::Full);
}

std::vector<CompilerContext>
PdbAstBuilderSwift::GetCompilerContextForType(PdbTypeSymId id) {
  SymbolFileNativePDB *pdb = GetSymbolFile();
  if (!pdb || id.index.isSimple())
    return {};
  CVType cvt = pdb->GetIndex().tpi().getType(id.index);
  if (!llvm::is_contained({LF_STRUCTURE, LF_CLASS}, cvt.kind()))
    return {};
  ClassRecord cr;
  if (llvm::Error err = TypeDeserializer::deserializeAs<ClassRecord>(cvt, cr)) {
    llvm::consumeError(std::move(err));
    return {};
  }
  // `So` is the substitution for the __C module of the types Swift imports
  // from Clang.
  llvm::StringRef unique = cr.hasUniqueName() ? cr.UniqueName : "";
  if (!unique.starts_with("$sSo") && !unique.starts_with("$eSo"))
    return {};
  llvm::SmallVector<llvm::StringRef, 4> scopes;
  cr.Name.split(scopes, "::");
  if (scopes.size() < 2)
    return {};
  std::vector<CompilerContext> context;
  for (llvm::StringRef scope : llvm::ArrayRef(scopes).drop_back())
    context.emplace_back(CompilerContextKind::Module, ConstString(scope));
  context.emplace_back(CompilerContextKind::AnyType,
                       ConstString(scopes.back()));
  return context;
}

Type::Payload PdbAstBuilderSwift::GetTypePayload(PdbTypeSymId type,
                                                 CompilerType ct) {
  SymbolFileNativePDB *pdb = GetSymbolFile();
  ConstString mangled = ct.GetMangledTypeName();
  if (!pdb || !mangled)
    return 0;
  TypePayloadSwift payload;
  if (GetFixedBufferContents(type, pdb->GetIndex().tpi()))
    payload.SetOption(TypePayloadSwift::Options::FixedValueBuffer);
  for (llvm::StringRef annotation : pdb->GetTopLevelEnvValues(
           ("annotation." + mangled.GetStringRef()).str())) {
    if (annotation == "swift.MarkerProtocol")
      payload.SetOption(TypePayloadSwift::Options::IsMarkerProtocol);
    else if (annotation == "swift.ObjCProtocol" ||
             annotation == "swift.ClassConstrainedProtocol")
      payload.SetOption(TypePayloadSwift::Options::IsClassConstrainedProtocol);
    else if (annotation == "swift.ForeignReferenceType")
      payload.SetOption(TypePayloadSwift::Options::IsForeignReferenceType);
    else if (annotation == "swift.CFType")
      payload.SetOption(TypePayloadSwift::Options::IsCFType);
  }
  return payload;
}

void PdbAstBuilderSwift::Dump(Stream &stream, llvm::StringRef filter,
                              bool show_color) {
  m_swift_ts.Dump(stream.AsRawOstream(), filter, show_color);
}

// Swift emits the private discriminator of a file, `_` and 32 hex digits, as a
// namespace, and CodeView describes namespaces like imported modules.
static bool IsSwiftPrivateDiscriminator(llvm::StringRef name) {
  return name.size() == 33 && name.consume_front("_") &&
         llvm::all_of(name, [](char c) { return llvm::isHexDigit(c); });
}

// See CodeViewDebug::emitNamespaces.
bool PdbAstBuilderSwift::ParseImportedModules(
    PdbCompilandId cu_id, std::vector<SourceModule> &imported_modules) {
  SymbolFileNativePDB *pdb = GetSymbolFile();
  if (!pdb)
    return false;
  CompilandIndexItem *cci =
      pdb->GetIndex().compilands().GetCompiland(cu_id.modi);
  if (!cci)
    return false;

  Log *log = GetLog(LLDBLog::Symbols);
  std::vector<llvm::StringRef> names;
  llvm::StringMap<llvm::StringRef> include_paths;
  unsigned depth = 0;
  for (const CVSymbol &sym : cci->m_debug_stream.getSymbolArray()) {
    if (symbolOpensScope(sym.kind())) {
      ++depth;
      continue;
    }
    if (symbolEndsScope(sym.kind())) {
      if (!depth) {
        pdb->GetObjectFile()->GetModule()->ReportError(
            "unbalanced scope end in the symbols of compile unit {0}",
            cu_id.modi);
        return false;
      }
      --depth;
      continue;
    }
    if (depth)
      continue;
    if (sym.kind() == S_UNAMESPACE) {
      UsingNamespaceSym ns(SymbolRecordKind::UsingNamespaceSym);
      if (llvm::Error err =
              SymbolDeserializer::deserializeAs<UsingNamespaceSym>(sym, ns)) {
        LLDB_LOG_ERROR(log, std::move(err),
                       "Failed to deserialize S_UNAMESPACE: {0}");
        continue;
      }
      if (!IsSwiftPrivateDiscriminator(ns.Name))
        names.push_back(ns.Name);
    } else if (sym.kind() == S_ENVBLOCK) {
      EnvBlockSym env(SymbolRecordKind::EnvBlockSym);
      if (llvm::Error err =
              SymbolDeserializer::deserializeAs<EnvBlockSym>(sym, env)) {
        LLDB_LOG_ERROR(log, std::move(err),
                       "Failed to deserialize S_ENVBLOCK: {0}");
        continue;
      }
      for (size_t i = 0; i + 1 < env.Fields.size(); i += 2) {
        llvm::StringRef key = env.Fields[i];
        if (key.consume_front("include-path."))
          include_paths[key] = env.Fields[i + 1];
      }
    }
  }

  for (llvm::StringRef name : names) {
    SourceModule module;
    llvm::SmallVector<llvm::StringRef, 4> components;
    name.split(components, "::");
    for (llvm::StringRef component : components)
      module.path.push_back(ConstString(component));
    auto path = include_paths.find(name);
    if (path != include_paths.end())
      module.search_path = ConstString(path->second);
    imported_modules.push_back(std::move(module));
  }
  return true;
}

static swift::Demangle::NodePointer
FindSwiftModuleNode(swift::Demangle::NodePointer node) {
  if (!node)
    return nullptr;
  if (node->getKind() == swift::Demangle::Node::Kind::Module)
    return node;
  for (swift::Demangle::NodePointer child : *node)
    if (swift::Demangle::NodePointer module = FindSwiftModuleNode(child))
      return module;
  return nullptr;
}

// TypeSystemSwiftTypeRef::GetSwiftModuleFor keys expression contexts on it.
std::vector<CompilerContext>
PdbAstBuilderSwift::GetCompilerContextForUID(PdbCompilandSymId id) {
  std::vector<CompilerContext> context;
  SymbolFileNativePDB *pdb = GetSymbolFile();
  if (!pdb)
    return context;
  CVSymbol sym = pdb->GetIndex().ReadSymbolRecord(id);
  if (sym.kind() != S_GPROC32 && sym.kind() != S_LPROC32)
    return context;
  ProcSym proc(static_cast<SymbolRecordKind>(sym.kind()));
  if (llvm::Error err = SymbolDeserializer::deserializeAs<ProcSym>(sym, proc)) {
    LLDB_LOG_ERROR(GetLog(LLDBLog::Symbols), std::move(err),
                   "Failed to deserialize ProcSym record: {0}");
    return context;
  }

  // `a::Foo::bar`, or the mangled name when there is no display name.
  llvm::StringRef name = proc.Name;
  llvm::StringRef module_name;
  llvm::StringRef base_name = name;
  swift::Demangle::Context demangle_ctx;
  if (swift::Demangle::isSwiftSymbol(name)) {
    if (swift::Demangle::NodePointer module =
            FindSwiftModuleNode(demangle_ctx.demangleSymbolAsNode(name)))
      if (module->hasText())
        module_name = module->getText();
  } else if (name.contains("::")) {
    module_name = name.split("::").first;
    base_name = name.rsplit("::").second;
  }
  if (module_name.empty())
    return context;
  context.emplace_back(CompilerContextKind::Module, ConstString(module_name));
  context.emplace_back(CompilerContextKind::Function, ConstString(base_name));
  return context;
}

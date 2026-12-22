# Explicit module builds fail to find the libstdc++ module map.
ifeq "$(OS)" "Linux"
SWIFT_ENABLE_EXPLICIT_MODULES := NO
endif
SWIFT_CXX_HEADER := swift-types.h
SWIFT_SOURCES := swift-types.swift
CXX_SOURCES := main.cpp
SWIFT_CXX_INTEROP := 1
SWIFTFLAGS_EXTRAS = -Xcc -I$(SRCDIR) -parse-as-library
# On Windows, bare -g emits CodeView, so the DWARF variant could not resolve
# source breakpoints in main.cpp. Use the flags of the variant (-gdwarf, or
# CodeView for PDB); leave other platforms unchanged.
ifeq "$(OS)" "Windows_NT"
CFLAGS = -I. $(DEBUG_INFO_FLAG)
else
CFLAGS = -I. -g
endif
include Makefile.rules

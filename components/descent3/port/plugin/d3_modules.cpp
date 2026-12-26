// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stands in for module/module.cpp: the script modules are part of the
// program (d3_script.inc), so "loading" one is a look in a table.
#include <cstring>
#include <strings.h>

#include "log.h"
#include "module.h"
#include "osiris_common.h"

#define DECLARE(m)                                                                                                     \
  extern "C" {                                                                                                         \
  char m##_InitializeDLL(tOSIRISModuleInit *);                                                                         \
  void m##_ShutdownDLL();                                                                                              \
  int m##_GetGOScriptID(const char *, uint8_t);                                                                        \
  void *m##_CreateInstance(int);                                                                                       \
  void m##_DestroyInstance(int, void *);                                                                               \
  int16_t m##_CallInstanceEvent(int, void *, int, tOSIRISEventInfo *);                                                 \
  int m##_SaveRestoreState(void *, uint8_t);                                                                           \
  }
#define DECLARE_LEVEL(m)                                                                                               \
  DECLARE(m) extern "C" int m##_GetTriggerScriptID(int, int);                                                          \
  extern "C" int m##_GetCOScriptList(int **, int **);
DECLARE_LEVEL(m_level1)
DECLARE_LEVEL(m_level8)
DECLARE(m_aigame)
DECLARE(m_generic)
DECLARE(m_clutter)

struct Entry {
  const char *module, *name;
  void *fn;
};
#define FN(n, m, f) {n, #f, (void *)m##_##f}
#define ENTRIES(n, m)                                                                                                  \
  FN(n, m, InitializeDLL), FN(n, m, ShutdownDLL), FN(n, m, GetGOScriptID), FN(n, m, CreateInstance),                    \
      FN(n, m, DestroyInstance), FN(n, m, CallInstanceEvent), FN(n, m, SaveRestoreState)
#define ENTRIES_LEVEL(n, m) ENTRIES(n, m), FN(n, m, GetTriggerScriptID), FN(n, m, GetCOScriptList)
static const Entry entries[] = {ENTRIES_LEVEL("level1", m_level1), ENTRIES_LEVEL("level8", m_level8),
                                ENTRIES("aigame", m_aigame), ENTRIES("generic", m_generic),
                                ENTRIES("clutter", m_clutter)};

const char *d3_static_module(const char *stem) {
  for (const Entry &e : entries)
    if (!strcasecmp(e.module, stem))
      return e.module;
  return nullptr;
}

std::filesystem::path mod_GetRealModuleName(const std::filesystem::path &name) { return name; }
bool mod_LoadModule(module_t *handle, const std::filesystem::path &name, int) {
  handle->handle = (decltype(handle->handle))d3_static_module(name.stem().c_str());
  return handle->handle != nullptr;
}
bool mod_FreeModule(module_t *handle) {
  handle->handle = nullptr;
  return true;
}
MODPROCADDRESS mod_GetSymbol(module_t *handle, const char *sym, uint8_t) {
  for (const Entry &e : entries)
    if (handle && handle->handle == (decltype(handle->handle))e.module && !strcmp(e.name, sym))
      return (MODPROCADDRESS)e.fn;
  return nullptr;
}
int mod_GetLastError() { return MODERR_NOERROR; }

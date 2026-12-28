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
#ifdef D3_PLAY // the names that engine.cmake makes files for
#define PLAY_LEVELS(X)                                                                                                 \
  X(trainingmission) X(level2) X(level3) X(level4) X(level5) X(level6) X(level7) X(level9) X(level10) X(level11)       \
  X(level12) X(level13) X(level14) X(level15) X(levels1) X(levels2)
#define PLAY_OBJECTS(X) X(aigame2) X(aigame3) X(aigame4) X(bosscamera)
#define X(n) DECLARE_LEVEL(m_##n)
PLAY_LEVELS(X)
#undef X
#define X(n) DECLARE(m_##n)
PLAY_OBJECTS(X)
#undef X
#endif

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
                                ENTRIES("clutter", m_clutter),
#ifdef D3_PLAY
#define X(n) ENTRIES_LEVEL(#n, m_##n),
                                PLAY_LEVELS(X)
#undef X
#define X(n) ENTRIES(#n, m_##n),
                                PLAY_OBJECTS(X)
#undef X
#endif
};

#ifdef D3_PLAY
#include "d3_host.h"
static const char *level_there;
static bool is_level(const char *module) {
#define X(n) if (!strcasecmp(module, #n)) return true;
  X(level1) X(level8) PLAY_LEVELS(X)
#undef X
  return false;
}
#endif

const char *d3_static_module(const char *stem) {
  for (const Entry &e : entries)
    if (!strcasecmp(e.module, stem))
      return e.module;
  return nullptr;
}

std::filesystem::path mod_GetRealModuleName(const std::filesystem::path &name) { return name; }
bool mod_LoadModule(module_t *handle, const std::filesystem::path &name, int) {
  const char *module = d3_static_module(name.stem().c_str());
#ifdef D3_PLAY
  if (module && is_level(module)) {
    // One level's script is in memory at a time
    if (level_there && level_there != module) {
      LOG_ERROR.printf("Script %s: %s is still there", module, level_there);
      return false;
    }
    void *at = nullptr;
    if (!d3_host_overlay(module, &at))
      return false;
    level_there = module;
    typedef void (*Constructor)();
    if (at)
      for (Constructor *c = ((Constructor **)at)[0]; c < ((Constructor **)at)[1]; c++)
        (*c)();
  }
#endif
  handle->handle = (decltype(handle->handle))module;
  return module != nullptr;
}
bool mod_FreeModule(module_t *handle) {
#ifdef D3_PLAY
  if (level_there && handle->handle == (decltype(handle->handle))level_there)
    level_there = nullptr;
#endif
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

#ifdef D3_PLAY
// The scripts' own vector library (scripts/osiris_vector.cpp) has this name for the engine's vm_NormalizeVectorFast()
#include "vecmat.h"
scalar vm_VectorNormalizeFast(vector *a) { return vm_NormalizeVectorFast(a); }
#endif

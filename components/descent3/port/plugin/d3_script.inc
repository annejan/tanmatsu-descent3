// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One script module of the engine, linked in: upstream loads each as a
// shared library, with its own copy of the DALLAS functions. Here every
// module is one source file, all of it in a namespace of its own
// (D3_MODULE), and its nine entry points get that name too.
// d3_modules.cpp has the table.
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <variant>
#include <vector>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "osiris_common.h"
#include "osiris_vector.h"
#include "crossplat.h"
#include "module.h"
#include "psrand.h"
#include "pstypes.h"

#define D3_CAT2(a, b) a##_##b
#define D3_CAT(a, b) D3_CAT2(a, b)
#define InitializeDLL D3_CAT(D3_MODULE, InitializeDLL)
#define ShutdownDLL D3_CAT(D3_MODULE, ShutdownDLL)
#define GetGOScriptID D3_CAT(D3_MODULE, GetGOScriptID)
#define CreateInstance D3_CAT(D3_MODULE, CreateInstance)
#define DestroyInstance D3_CAT(D3_MODULE, DestroyInstance)
#define CallInstanceEvent D3_CAT(D3_MODULE, CallInstanceEvent)
#define GetTriggerScriptID D3_CAT(D3_MODULE, GetTriggerScriptID)
#define GetCOScriptList D3_CAT(D3_MODULE, GetCOScriptList)
#define SaveRestoreState D3_CAT(D3_MODULE, SaveRestoreState)

namespace D3_MODULE {
#include "scripts/osiris_import.cpp"
#ifdef D3_DALLAS
#include "scripts/DallasFuncs.cpp"
#endif
#include D3_SCRIPT
}

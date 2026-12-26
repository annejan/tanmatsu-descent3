// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Before every C++ file of the plugin. errno is thread-local in the app, and
// the plugin cannot name such a variable: it asks the app for its address.
#pragma once
#include <errno.h>
#ifdef __cplusplus
extern "C"
#endif
int *d3_errno(void);
#undef errno
#define errno (*d3_errno())

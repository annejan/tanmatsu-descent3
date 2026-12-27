// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Before the files of D3_FLOAT_SOURCES (engine.cmake): sqrt() and the others of a float stay float, one instruction
// or a short routine, not the C library's double.
#pragma once
#include <cmath>
#include <math.h>
using std::acos;
using std::asin;
using std::ceil;
using std::cos;
using std::exp;
using std::fabs;
using std::floor;
using std::pow;
using std::sin;
using std::sqrt;
using std::tan;

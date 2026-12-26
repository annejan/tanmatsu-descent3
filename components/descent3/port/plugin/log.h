// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stands in for the engine's logger/log.h (plog). Verbose and debug lines
// cost nothing; the others go to d3_log_line(), which holds back a line that
// repeats: a large level gives the same warning twenty times a frame.
#pragma once
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

void d3_log_line(char level, const void *site, const char *text);

struct D3LogRec {
  char level;
  const void *site; // the first text of the line: the same for every line of one place
  int n = 0;
  char buf[240];
  explicit D3LogRec(char l) : level(l), site(nullptr) { buf[0] = 0; }
  ~D3LogRec() { d3_log_line(level, site, buf); }
  D3LogRec &printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    if (!site)
      site = fmt;
    va_list a;
    va_start(a, fmt);
    int r = vsnprintf(buf + n, sizeof buf - n, fmt, a);
    va_end(a);
    if (r > 0)
      n = n + r < (int)sizeof buf ? n + r : (int)sizeof buf - 1;
    return *this;
  }
  void put(const char *s) { printf("%s", s ? s : "(null)"); }
  D3LogRec &operator<<(const char *s) {
    if (!site)
      site = s;
    put(s);
    return *this;
  }
  D3LogRec &operator<<(const std::string &s) { put(s.c_str()); return *this; }
  D3LogRec &operator<<(const std::filesystem::path &s) { put(s.c_str()); return *this; }
  D3LogRec &operator<<(const std::vector<std::filesystem::path> &v) {
    for (auto &p : v)
      printf("%s ", p.c_str());
    return *this;
  }
  template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>>> D3LogRec &operator<<(T v) {
    if constexpr (std::is_same_v<T, char>)
      return printf("%c", v);
    else if constexpr (std::is_floating_point_v<T>)
      return printf("%g", (double)v);
    else
      return printf("%lld", (long long)v);
  }
};
#define D3_LOG(c, l)                                                                                                   \
  if (!(c)) {                                                                                                          \
    ;                                                                                                                  \
  } else                                                                                                               \
    D3LogRec(l)
#define LOG_VERBOSE D3_LOG(false, 'V')
#define LOG_DEBUG D3_LOG(false, 'D')
#define LOG_INFO D3_LOG(true, 'I')
#define LOG_WARNING D3_LOG(true, 'W')
#define LOG_ERROR D3_LOG(true, 'E')
#define LOG_FATAL D3_LOG(true, 'F')
#define LOG_VERBOSE_IF(c) D3_LOG(false && (c), 'V')
#define LOG_DEBUG_IF(c) D3_LOG(false && (c), 'D')
#define LOG_INFO_IF(c) D3_LOG(c, 'I')
#define LOG_WARNING_IF(c) D3_LOG(c, 'W')
#define LOG_ERROR_IF(c) D3_LOG(c, 'E')
#define LOG_FATAL_IF(c) D3_LOG(c, 'F')

// Named by the interfaces of modules that this build has not
namespace plog {
enum Severity { none };
struct IAppender {
  Severity getMaxSeverity() { return none; }
};
inline IAppender *get() { return nullptr; }
} // namespace plog

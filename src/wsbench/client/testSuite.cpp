/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/testSuite.hpp"

#include <chrono>

#include <sys/utsname.h>

using wsbench::client::HttpConnection;
using wsbench::client::SystemInfo;

namespace {

#if defined(__clang__)
  const std::string RUNTIME_VERSION = "Clang " __clang_version__;
#elif defined(__GNUC__)
  const std::string RUNTIME_VERSION = "GCC " __VERSION__;
#else
  const std::string RUNTIME_VERSION = "C++ " + std::to_string(__cplusplus);
#endif

  const std::string RUNTIME_VENDOR = "AnCH Framework";

}

// SystemInfo +
SystemInfo
SystemInfo::gather(const wsbench::client::Settings& settings) {
  SystemInfo info;
  info.cpu = settings.cpu;
  info.memory = settings.memory;
  info.runtime = RUNTIME_VERSION;
  info.vendor = RUNTIME_VENDOR;
  struct ::utsname name{};
  if(::uname(&name) == 0) {
    info.osName = name.sysname;
    info.osVersion = name.release;
  } else {
    info.osName = "unknown";
    info.osVersion = "unknown";
  }
  return info;
}
// SystemInfo -

// HttpConnection +
HttpConnection::HttpConnection(const wsbench::client::ConnectionConfig& config):
  _client(config.transports(), config.baseUrl),
  _valid(true) {
  // Nothing to do
}

anch::rest::Client&
HttpConnection::client() noexcept {
  return _client;
}

bool
HttpConnection::isValid() const noexcept {
  return _valid;
}

void
HttpConnection::invalidate() noexcept {
  _valid = false;
}

bool
HttpConnection::keepAfter(const std::exception& error) noexcept {
  return dynamic_cast<const anch::rest::TransportError*>(&error) == nullptr;
}
// HttpConnection -

int64_t
wsbench::client::now() noexcept {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool
wsbench::client::isMapper(std::string_view mapper) noexcept {
  return mapper == "manual" || mapper == "dozer" || mapper == "mapstruct";
}

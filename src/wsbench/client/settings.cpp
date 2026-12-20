/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/settings.hpp"

#include <charconv>
#include <stdexcept>

#include "rest/curlTransport.hpp"

using wsbench::client::Settings;

namespace {

  template<typename N>
  N
  number(const anch::conf::Configuration& conf, const std::string& path, N defaultValue) {
    std::optional<std::string> value = conf.value(path);
    if(!value || value->empty()) {
      return defaultValue;
    }
    N res{};
    auto [end, error] = std::from_chars(value->data(), value->data() + value->size(), res);
    if(error != std::errc() || end != value->data() + value->size()) {
      throw std::invalid_argument("Invalid number for " + path + ": " + *value);
    }
    return res;
  }

}

Settings
Settings::read(const anch::conf::Configuration& conf) {
  Settings settings;
  settings.host = conf.value("wsbench-client.host").value_or(settings.host);
  settings.port = number<uint16_t>(conf, "wsbench-client.port", settings.port);
  settings.basePath = conf.value("wsbench-client.base-url").value_or(settings.basePath);
  settings.dataset = conf.value("wsbench-client.dataset").value_or(settings.dataset);
  settings.cpu = conf.value("wsbench-client.cpu").value_or(settings.cpu);
  settings.memory = conf.value("wsbench-client.memory").value_or(settings.memory);
  settings.connectTimeout = std::chrono::milliseconds(number<int64_t>(conf, "wsbench-client.connect-timeout", settings.connectTimeout.count()));
  settings.timeout = std::chrono::milliseconds(number<int64_t>(conf, "wsbench-client.timeout", settings.timeout.count()));
  return settings;
}

std::string
Settings::baseUrl() const {
  return "http://" + host + ':' + std::to_string(port) + basePath;
}

std::string
wsbench::client::mapperHeader(std::string_view mapper) {
  if(mapper == "dozer") {
    return "DOZER";
  }
  if(mapper == "mapstruct") {
    return "MAPSTRUCT";
  }
  return "MANUAL";
}

wsbench::client::TransportFactory
wsbench::client::curlTransports(const Settings& settings) {
  anch::rest::TransportConfig config;
  config.connectTimeout = settings.connectTimeout;
  config.timeout = settings.timeout;
  config.proxy = ""; // no proxy, as Java client: curl does not read proxy environment variables at each request
  return [config]() -> std::unique_ptr<anch::rest::Transport> {
    return std::make_unique<anch::rest::CurlTransport>(config);
  };
}

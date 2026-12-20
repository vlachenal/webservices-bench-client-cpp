/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "cli/args.hpp"
#include "cli/utils.hpp"
#include "conf/configuration.hpp"
#include "log/loggerFactory.hpp"
#include "wsbench/client/dataset.hpp"
#include "wsbench/client/protobufClient.hpp"
#include "wsbench/client/restClient.hpp"
#include "wsbench/client/thriftClient.hpp"

namespace {

  /*! Command line options */
  struct Options {
    std::optional<std::string> protocol;
    uint32_t nbThread = 0;
    std::optional<std::string> compression;
    std::optional<std::string> comment;
    std::optional<std::string> mapper;
    std::filesystem::path confDir = ".";
  };

  std::unique_ptr<wsbench::client::Runner>
  makeRunner(const std::string& protocol, const wsbench::client::Settings& settings) {
    wsbench::client::TransportFactory transports = wsbench::client::curlTransports(settings);
    if(protocol == "rest") {
      return std::make_unique<wsbench::client::RestClient>(settings, std::move(transports));
    }
    if(protocol == "thrift") {
      return std::make_unique<wsbench::client::ThriftClient>(settings, std::move(transports));
    }
    if(protocol == "protobuf") {
      return std::make_unique<wsbench::client::ProtobufClient>(settings, std::move(transports));
    }
    return nullptr;
  }

}

int
main(int argc, char** argv) {
#ifdef __GLIBC__
  // Memory freed by a call is kept for the next ones, as in the JVM heap of the Java client: list calls allocate
  // large temporaries (vector of 1001 customers growing up to 311 KB) that glibc would give back to the system (heap
  // top trimmed, mmap blocks unmapped), the next call faulting their pages again
  mallopt(M_MMAP_THRESHOLD, 32 * 1024 * 1024);
  mallopt(M_TRIM_THRESHOLD, 64 * 1024 * 1024);
#endif
  anch::cli::App application = {
    .name = "wsbench-client-cpp",
    .description = "webservices-bench C++ client: run a test suite against webservices-bench server",
    .version = "1.0.0",
    .author = "Vincent Lachenal",
    .copyright = "Copyright © 2017 Vincent Lachenal",
    .licence = "WTFPL 2.0"
  };
  Options opts;
  {
    anch::cli::ArgHandler handler(application, {
	{.handler = anch::cli::bindStr(opts.compression), .sopt = 'z', .lopt = "compression", .value = true, .name = "COMPRESSION",
	 .description = "HTTP compression stored in test suite ('none' or 'null' for no compression)"},
	{.handler = anch::cli::bindStr(opts.comment), .sopt = 'c', .lopt = "comment", .value = true, .name = "COMMENT",
	 .description = "Test suite comment"},
	{.handler = anch::cli::bindStr(opts.mapper), .sopt = 'm', .lopt = "mapper", .value = true, .name = "MAPPER",
	 .description = "Server mapper: manual (default), dozer or mapstruct"},
	{.handler = anch::cli::bindPath(opts.confDir), .sopt = 'f', .lopt = "conf-dir", .value = true, .name = "DIR",
	 .description = "Folder of wsbench-client.ini (default: current directory)"},
	{.handler = anch::cli::bindStr(opts.protocol), .value = true, .name = "PROTOCOL",
	 .description = "Protocol: rest, thrift or protobuf"},
	{.handler = anch::cli::bindNum(opts.nbThread), .value = true, .name = "NB_CALLS",
	 .description = "Number of simultaneous calls"}
      });
    handler.handle(argc, argv); // prints help and exits on invalid or missing arguments
  }

  // Check arguments +
  wsbench::client::RunOptions options;
  if(opts.nbThread < 1) {
    std::cerr << "Number of simultaneous calls must be at least 1" << std::endl;
    return 1;
  }
  options.nbThread = opts.nbThread;
  if(opts.compression && *opts.compression != "none" && *opts.compression != "null") {
    options.compression = opts.compression;
  }
  options.comment = opts.comment;
  options.mapper = opts.mapper.value_or("manual");
  if(!wsbench::client::isMapper(options.mapper)) {
    std::cerr << "Invalid mapper: " << options.mapper << " (manual, dozer or mapstruct)" << std::endl;
    return 1;
  }
  // Check arguments -

  try {
    anch::conf::Configuration::loader().folders({opts.confDir}).name("wsbench-client").load();
    const anch::log::Logger& log = anch::log::LoggerFactory::getLogger("wsbench::client");
    const wsbench::client::Settings settings = wsbench::client::Settings::read(anch::conf::Configuration::inst());
    std::unique_ptr<wsbench::client::Runner> runner = makeRunner(*opts.protocol, settings);
    if(!runner) {
      std::cerr << "Invalid protocol: " << *opts.protocol << " (rest, thrift or protobuf)" << std::endl;
      return 1;
    }
    log.info("Load data set ", settings.dataset);
    const std::vector<wsbench::client::Customer> dataset = wsbench::client::loadDataSet(settings.dataset);
    log.info("Run ", *opts.protocol, " test suite on ", settings.baseUrl());
    runner->run(options, dataset);
  } catch(const std::exception& error) {
    std::cerr << "Test suite has failed: " << error.what() << std::endl;
    return 2;
  }
  return 0;
}

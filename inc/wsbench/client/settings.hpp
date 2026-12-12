/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "conf/configuration.hpp"
#include "rest/transport.hpp"

namespace wsbench::client {

  /*!
   * \brief Client settings ( \c wsbench-client section of the configuration)
   *
   * \author Vincent Lachenal
   */
  struct Settings {

    // Attributes +
    /*! Server host ( \c wsbench-client.host ) */
    std::string host = "localhost";
    /*! Server port ( \c wsbench-client.port ) */
    uint16_t port = 8080;
    /*! Server base path, \c /webservices-bench for example ( \c wsbench-client.base-url ) */
    std::string basePath;
    /*! Data set file ( \c wsbench-client.dataset ) */
    std::string dataset = "data_set.json";
    /*! Client CPU stored in test suites ( \c wsbench-client.cpu ) */
    std::string cpu = "unknown";
    /*! Client memory stored in test suites ( \c wsbench-client.memory ) */
    std::string memory = "unknown";
    /*! HTTP connection timeout ( \c wsbench-client.connect-timeout , milliseconds) */
    std::chrono::milliseconds connectTimeout{10000};
    /*! HTTP request timeout ( \c wsbench-client.timeout , milliseconds) */
    std::chrono::milliseconds timeout{30000};
    // Attributes -

    // Methods +
    /*!
     * Read settings from configuration (absent values keep their default)
     *
     * \param conf the configuration
     *
     * \return the settings
     *
     * \throw std::invalid_argument on invalid number
     */
    static Settings read(const anch::conf::Configuration& conf);

    /*!
     * Server base URL: \c http://<host>:<port><base path>
     *
     * \return the URL
     */
    std::string baseUrl() const;
    // Methods -

  };

  /*!
   * \brief Test suite run options (command line)
   *
   * \author Vincent Lachenal
   */
  struct RunOptions {
    /*! Number of simultaneous calls */
    uint32_t nbThread = 1;
    /*! HTTP compression (stored in test suite only, as Java client) */
    std::optional<std::string> compression;
    /*! Test suite comment */
    std::optional<std::string> comment;
    /*! Server mapper: \c manual , \c dozer or \c mapstruct */
    std::string mapper = "manual";
  };

  /*!
   * Mapper name in upper case ( \c mapper HTTP header, REST test suite)
   *
   * \param mapper the mapper ( \c manual , \c dozer or \c mapstruct )
   *
   * \return \c MANUAL , \c DOZER or \c MAPSTRUCT ( \c MANUAL for unknown mapper)
   */
  std::string mapperHeader(std::string_view mapper);

  /*! HTTP transport factory: one transport for each pooled connection */
  using TransportFactory = std::function<std::unique_ptr<anch::rest::Transport>()>;

  /*!
   * curl transports factory
   *
   * \param settings the settings (timeouts)
   *
   * \return the factory
   */
  wsbench::client::TransportFactory curlTransports(const wsbench::client::Settings& settings);

}

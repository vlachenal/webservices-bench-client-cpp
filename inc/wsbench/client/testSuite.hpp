/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "log/logger.hpp"
#include "resourcePool.hpp"
#include "rest/client.hpp"
#include "wsbench/client/dto.hpp"
#include "wsbench/client/settings.hpp"

namespace wsbench::client {

  /*!
   * \brief Client system informations stored in test suites
   *
   * \author Vincent Lachenal
   */
  struct SystemInfo {
    /*! CPU (configuration) */
    std::string cpu;
    /*! Memory (configuration) */
    std::string memory;
    /*! Runtime: the compiler (Java client: JVM version) */
    std::string runtime;
    /*! Runtime vendor: \c AnCH Framework (Java client: JVM vendor) */
    std::string vendor;
    /*! OS name ( \c uname ) */
    std::string osName;
    /*! OS version ( \c uname ) */
    std::string osVersion;

    /*!
     * Gather system informations
     *
     * \param settings the settings (CPU and memory)
     *
     * \return the informations
     */
    static SystemInfo gather(const wsbench::client::Settings& settings);
  };

  /*!
   * \brief Pooled connection configuration
   *
   * \author Vincent Lachenal
   */
  struct ConnectionConfig {
    /*! Server base URL */
    std::string baseUrl;
    /*! Transport factory */
    wsbench::client::TransportFactory transports;
  };

  /*!
   * \brief HTTP connection: an \c anch::rest::Client with its own transport.\n
   * \c anch::rest::CurlTransport serializes its requests: every simultaneous call uses its own connection
   * (pool of \c nbThread connections, as Java client Thrift clients pool).
   *
   * \author Vincent Lachenal
   */
  class HttpConnection {

    // Attributes +
  private:
    /*! REST client */
    anch::rest::Client _client;

    /*! Connection is still valid (connection with transport error is dropped from pool) */
    bool _valid;
    // Attributes -

    // Constructors +
  public:
    /*!
     * \ref HttpConnection constructor
     *
     * \param config the configuration
     */
    explicit HttpConnection(const wsbench::client::ConnectionConfig& config);

    HttpConnection(const HttpConnection&) = delete;

    HttpConnection(HttpConnection&&) = delete;
    // Constructors -

    // Destructor +
  public:
    /*! \ref HttpConnection destructor */
    virtual ~HttpConnection() = default;
    // Destructor -

    // Operators +
  public:
    HttpConnection& operator=(const HttpConnection&) = delete;

    HttpConnection& operator=(HttpConnection&&) = delete;
    // Operators -

    // Accessors +
  public:
    /*!
     * REST client getter
     *
     * \return the client
     */
    anch::rest::Client& client() noexcept;

    /*!
     * Check if connection can be used again (\c anch::Validable )
     *
     * \return \c true when no transport error has been raised
     */
    bool isValid() const noexcept;

    /*! Drop connection after a transport error */
    void invalidate() noexcept;
    // Accessors -

    // Methods +
  public:
    /*!
     * Check if connection can be used after an error
     *
     * \param error the error
     *
     * \return \c false for \c anch::rest::TransportError
     */
    static bool keepAfter(const std::exception& error) noexcept;
    // Methods -

  };

  /*!
   * \brief Test suite runner (protocol independent part)
   *
   * \author Vincent Lachenal
   */
  class Runner {

    // Destructor +
  public:
    /*! \ref Runner destructor */
    virtual ~Runner() = default;
    // Destructor -

    // Methods +
  public:
    /*!
     * Run test suite: delete every customers, create data set customers, list them (one call for each customer),
     * get every customer details, send client statistics to server and delete every customers.
     *
     * \param options the run options
     * \param dataset the data set
     *
     * \throw std::exception on error outside customers calls (deletion and statistics)
     */
    virtual void run(const wsbench::client::RunOptions& options, const std::vector<wsbench::client::Customer>& dataset) = 0;
    // Methods -

  };

  /*!
   * \brief Abstract test suite, as Java client \c AbstractClientTestSuite
   *
   * Each step (creation, list, details) adds one task for each customer in a thread pool of \c nbThread threads
   * which is started once every tasks have been added. Each call is timed by this class: implementations raise an
   * exception on error.
   *
   * \tparam T the protocol customer type
   *
   * \author Vincent Lachenal
   */
  template<typename T>
  class ClientTestSuite: public wsbench::client::Runner {

    // Attributes +
  protected:
    /*! Settings */
    const wsbench::client::Settings& _settings;

    /*! Transports factory */
    wsbench::client::TransportFactory _transports;

    /*! Protocol */
    std::string _protocol;

    /*! Run options */
    wsbench::client::RunOptions _options;

    /*! Test suite customers */
    std::vector<T> _customers;

    /*! Logger */
    const anch::log::Logger& _log;

  private:
    /*! Calls */
    std::vector<wsbench::client::Call> _calls;

    /*! Calls mutex */
    std::mutex _mutex;
    // Attributes -

    // Constructors +
  public:
    /*!
     * \ref ClientTestSuite constructor
     *
     * \param settings the settings
     * \param transports the transports factory
     * \param protocol the protocol
     */
    ClientTestSuite(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports, std::string protocol);
    // Constructors -

    // Methods +
  public:
    /*!
     * \copydoc Runner::run
     */
    virtual void run(const wsbench::client::RunOptions& options, const std::vector<wsbench::client::Customer>& dataset) override;

  protected:
    /*!
     * Initialize test suite (connections) and convert data set to protocol customers
     *
     * \param dataset the data set
     *
     * \return the customers
     */
    virtual std::vector<T> initialize(const std::vector<wsbench::client::Customer>& dataset) = 0;

    /*!
     * Delete every customers
     *
     * \throw std::exception on error
     */
    virtual void deleteAll() = 0;

    /*!
     * Create customer: customer identifier is set on success
     *
     * \param customer the customer
     * \param requestSeq the request sequence
     *
     * \throw std::exception on error
     */
    virtual void createCustomer(T& customer, int32_t requestSeq) = 0;

    /*!
     * List every customers
     *
     * \param requestSeq the request sequence
     *
     * \throw std::exception on error
     */
    virtual void listAll(int32_t requestSeq) = 0;

    /*!
     * Get customer details
     *
     * \param customer the customer
     * \param requestSeq the request sequence
     *
     * \throw std::exception on error
     */
    virtual void getDetails(const T& customer, int32_t requestSeq) = 0;

    /*!
     * Send client statistics to server and purge server statistics
     *
     * \param system the client system informations
     * \param calls the calls
     *
     * \throw std::exception on error
     */
    virtual void consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) = 0;

    /*!
     * Error message of a failed call
     *
     * \param error the error
     *
     * \return \c "<status> <body>" for HTTP errors (as Java client), the exception message otherwise
     */
    static std::string errorMessage(const std::exception& error);

  private:
    /*!
     * Execute step: call \c test once for each customer, \c nbThread calls at the same time
     *
     * \param method the method name
     * \param test the call
     */
    template<typename F>
    void executeStep(std::string_view method, F test);
    // Methods -

  };

  /*!
   * \brief Test suite with a pool of \c nbThread connections
   *
   * \tparam T the protocol customer type
   * \tparam C the connection type (constructed from \ref ConnectionConfig , with \c isValid() , \c invalidate()
   *         and \c keepAfter(error) )
   *
   * \author Vincent Lachenal
   */
  template<typename T, typename C = wsbench::client::HttpConnection>
  class PooledTestSuite: public wsbench::client::ClientTestSuite<T> {

    // Attributes +
  private:
    /*! Connections pool */
    std::unique_ptr<anch::ResourcePool<C, wsbench::client::ConnectionConfig>> _pool;
    // Attributes -

    // Constructors +
  public:
    using wsbench::client::ClientTestSuite<T>::ClientTestSuite;
    // Constructors -

    // Methods +
  protected:
    /*! Create connections pool: \c nbThread connections, created on demand */
    void openPool();

    /*!
     * Execute function with a pooled connection. Connection is dropped when \c C::keepAfter returns \c false for
     * the raised error.
     *
     * \param func the function to call with the connection
     *
     * \return the function result
     */
    template<typename F>
    decltype(auto) withConnection(F&& func);
    // Methods -

  };

  /*!
   * Current timestamp: \c std::chrono::steady_clock nanoseconds (as Java client \c System.nanoTime() and servers
   * call statistics)
   *
   * \return the timestamp
   */
  int64_t now() noexcept;

  /*!
   * Check that mapper is valid
   *
   * \param mapper the mapper
   *
   * \return \c true for \c manual , \c dozer and \c mapstruct
   */
  bool isMapper(std::string_view mapper) noexcept;

}

#include "wsbench/client/impl/testSuite.hpp"

/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include "CustomerService.h"
#include "codec/thrift.hpp"
#include "rest/thriftTransport.hpp"
#include "wsbench/client/testSuite.hpp"

namespace wsbench::client {

  /*!
   * \brief Thrift customer service client over HTTP ( \c /thrift/customer , compact protocol as Java client)
   *
   * The client (code generated with \c templates option) is instantiated on the protocol that
   * \c anch::rest::thriftClientProtocol creates on the HTTP transport: it calls the protocol, and the protocol calls
   * the transport, without virtual call per value.
   *
   * \author Vincent Lachenal
   */
  class ThriftConnection: public wsbench::client::HttpConnection {
  public:
    /*! Compact protocol, as Java client and servers ( \c application/vnd.apache.thrift.compact content type) */
    static constexpr anch::codec::ThriftProtocol PROTOCOL = anch::codec::ThriftProtocol::COMPACT;

    /*! Protocol instantiated on the HTTP transport */
    using Protocol = anch::codec::ThriftConcreteProtocol<PROTOCOL, anch::rest::ThriftTransport>;

    // Attributes +
  private:
    /*! Customer service client */
    wsbench::thrift::CustomerServiceClientT<Protocol> _customers;
    // Attributes -

    // Constructors +
  public:
    /*!
     * \ref ThriftConnection constructor
     *
     * \param config the configuration
     */
    explicit ThriftConnection(const wsbench::client::ConnectionConfig& config);
    // Constructors -

    // Accessors +
  public:
    /*!
     * Customer service client getter
     *
     * \return the client
     */
    wsbench::thrift::CustomerServiceClientT<Protocol>& customers() noexcept;
    // Accessors -

    // Methods +
  public:
    /*!
     * Check if connection can be used after an error
     *
     * \param error the error
     *
     * \return \c true for service exceptions and HTTP errors (as Java client)
     */
    static bool keepAfter(const std::exception& error) noexcept;
    // Methods -

  };

  /*!
   * \brief Thrift (HTTP) test suite: \c /thrift/customer and \c /thrift/statistics
   *
   * \author Vincent Lachenal
   */
  class ThriftClient: public wsbench::client::PooledTestSuite<wsbench::thrift::Customer, wsbench::client::ThriftConnection> {

    // Constructors +
  public:
    /*!
     * \ref ThriftClient constructor
     *
     * \param settings the settings
     * \param transports the transports factory
     */
    ThriftClient(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports);
    // Constructors -

    // Methods +
  protected:
    virtual std::vector<wsbench::thrift::Customer> initialize(const std::vector<wsbench::client::Customer>& dataset) override;

    virtual void deleteAll() override;

    virtual void createCustomer(wsbench::thrift::Customer& customer, int32_t requestSeq) override;

    virtual void listAll(int32_t requestSeq) override;

    virtual void getDetails(const wsbench::thrift::Customer& customer, int32_t requestSeq) override;

    virtual void consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) override;

  private:
    /*!
     * Request header
     *
     * \param requestSeq the request sequence
     *
     * \return the header
     */
    wsbench::thrift::Header header(int32_t requestSeq) const;
    // Methods -

  };

}

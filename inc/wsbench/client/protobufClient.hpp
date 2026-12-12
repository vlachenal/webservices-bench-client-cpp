/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include "customer.pb.h"
#include "wsbench/client/testSuite.hpp"

namespace wsbench::client {

  /*!
   * \brief Protocol Buffers (REST) test suite: \c /protobuf/customer and \c /protobuf/stats
   *
   * \author Vincent Lachenal
   */
  class ProtobufClient: public wsbench::client::PooledTestSuite<webservicebench::Customer> {

    // Constructors +
  public:
    /*!
     * \ref ProtobufClient constructor
     *
     * \param settings the settings
     * \param transports the transports factory
     */
    ProtobufClient(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports);
    // Constructors -

    // Methods +
  protected:
    virtual std::vector<webservicebench::Customer> initialize(const std::vector<wsbench::client::Customer>& dataset) override;

    virtual void deleteAll() override;

    virtual void createCustomer(webservicebench::Customer& customer, int32_t requestSeq) override;

    virtual void listAll(int32_t requestSeq) override;

    virtual void getDetails(const webservicebench::Customer& customer, int32_t requestSeq) override;

    virtual void consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) override;
    // Methods -

  };

}

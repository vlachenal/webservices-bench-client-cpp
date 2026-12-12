/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/restClient.hpp"

#include <stdexcept>

#include "codec/json.hpp"
#include "json/json.hpp"

using wsbench::client::Customer;
using wsbench::client::RestClient;

namespace {

  /*! Details of a customer which has not been created */
  constexpr const char* NOT_CREATED = "Customer has no identifier: its creation has failed";

  constexpr const char* CUST_ENDPOINT = "/rest/customer";

  constexpr const char* STATS_ENDPOINT = "/rest/stats";

  constexpr const char* TEXT_PLAIN = "text/plain";

}

// Constructors +
RestClient::RestClient(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports):
  wsbench::client::PooledTestSuite<Customer>(settings, std::move(transports), "rest") {
  // As Java client (Jackson): unknown fields (HATEOAS links for example) are ignored, absent values are not written
  anch::json::MappingOptions& options = anch::codec::Json::options(anch::codec::Side::CLIENT);
  options.deserialize_ignore_unknown_field = true;
  options.deserialize_max_discard_char = -1; // indented responses
  options.serialize_empty_col = false;
}
// Constructors -

// Methods +
std::vector<Customer>
RestClient::initialize(const std::vector<Customer>& dataset) {
  openPool();
  return dataset;
}

void
RestClient::deleteAll() {
  withConnection([](wsbench::client::HttpConnection& conn) {
    conn.client().del(CUST_ENDPOINT).execute();
  });
}

void
RestClient::createCustomer(Customer& customer, int32_t requestSeq) {
  anch::rest::Response res = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().post(CUST_ENDPOINT)
      .header(anch::rest::header::ACCEPT, TEXT_PLAIN)
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .body<anch::codec::Json>(customer)
      .send();
  });
  if(res.getStatus() != anch::rest::Status::CREATED) {
    throw anch::rest::HttpError(std::move(res));
  }
  customer.id = res.content();
}

void
RestClient::listAll(int32_t requestSeq) {
  std::vector<Customer> customers = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().get(CUST_ENDPOINT)
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .accept<anch::codec::Json>()
      .as<std::vector<Customer>>();
  });
  if(customers.size() != _customers.size()) {
    _log.warn("Customers size should be ", _customers.size(), " instead of ", customers.size());
  }
}

void
RestClient::getDetails(const Customer& customer, int32_t requestSeq) {
  if(!customer.id) {
    throw std::runtime_error(NOT_CREATED);
  }
  const std::string& id = *customer.id;
  Customer cust = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().get(std::string(CUST_ENDPOINT) + "/{id}", id)
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .accept<anch::codec::Json>()
      .as<Customer>();
  });
  if(cust.id != id) {
    _log.warn("Customer should have ", id, " instead of ", cust.id.value_or("null"));
  }
}

void
RestClient::consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) {
  wsbench::client::TestSuite suite;
  // Gather system informations +
  suite.jvm = system.runtime;
  suite.vendor = system.vendor;
  suite.osFamily = system.osName;
  suite.osVersion = system.osVersion;
  suite.cpu = system.cpu;
  suite.memory = system.memory;
  // Gather system informations -
  // Gather test suite informations +
  suite.nbThread = static_cast<int32_t>(_options.nbThread);
  suite.protocol = _protocol;
  suite.compression = _options.compression;
  suite.comment = _options.comment;
  suite.calls = calls;
  suite.mapper = wsbench::client::mapperHeader(_options.mapper);
  // Gather test suite informations -
  withConnection([&suite](wsbench::client::HttpConnection& conn) {
    conn.client().put(STATS_ENDPOINT).body<anch::codec::Json>(suite).execute();
    conn.client().del(STATS_ENDPOINT).execute();
  });
}
// Methods -

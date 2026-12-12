/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/thriftClient.hpp"

#include <stdexcept>

#include "StatsService.h"
#include "codec/thrift.hpp"
#include "rest/httpError.hpp"
#include "wsbench/client/dataset.hpp"

namespace th = wsbench::thrift;

using wsbench::client::ThriftClient;
using wsbench::client::ThriftConnection;

namespace {

  /*! Details of a customer which has not been created */
  constexpr const char* NOT_CREATED = "Customer has no identifier: its creation has failed";

  constexpr const char* CUST_ENDPOINT = "/thrift/customer";

  constexpr const char* STATS_ENDPOINT = "/thrift/statistics";

  /*! Compact protocol, as Java client and servers ( \c application/vnd.apache.thrift.compact content type) */
  constexpr anch::codec::ThriftProtocol PROTOCOL = anch::codec::ThriftProtocol::COMPACT;

  th::Mapper::type
  mapper(std::string_view name) {
    if(name == "dozer") {
      return th::Mapper::DOZER;
    }
    if(name == "mapstruct") {
      return th::Mapper::MAPSTRUCT;
    }
    return th::Mapper::MANUAL;
  }

}

// ThriftConnection +
ThriftConnection::ThriftConnection(const wsbench::client::ConnectionConfig& config):
  wsbench::client::HttpConnection(config),
  _transport(std::make_shared<anch::rest::ThriftTransport>(client(), CUST_ENDPOINT, PROTOCOL)),
  _customers(anch::codec::thriftProtocol(PROTOCOL, _transport)) {
  // Nothing to do
}

th::CustomerServiceClient&
ThriftConnection::customers() noexcept {
  return _customers;
}

bool
ThriftConnection::keepAfter(const std::exception& error) noexcept {
  return dynamic_cast<const th::CustomerException*>(&error) != nullptr
    || dynamic_cast<const anch::rest::HttpError*>(&error) != nullptr;
}
// ThriftConnection -

// Constructors +
ThriftClient::ThriftClient(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports):
  wsbench::client::PooledTestSuite<th::Customer, ThriftConnection>(settings, std::move(transports), "thrift") {
  // Nothing to do
}
// Constructors -

// Methods +
th::Header
ThriftClient::header(int32_t requestSeq) const {
  th::Header header;
  header.__set_requestSeq(requestSeq);
  header.__set_mapper(mapper(_options.mapper));
  return header;
}

std::vector<th::Customer>
ThriftClient::initialize(const std::vector<wsbench::client::Customer>& dataset) {
  openPool();
  std::vector<th::Customer> customers;
  customers.reserve(dataset.size());
  for(const wsbench::client::Customer& customer : dataset) {
    customers.push_back(wsbench::client::toThrift(customer));
  }
  return customers;
}

void
ThriftClient::deleteAll() {
  withConnection([](ThriftConnection& conn) {
    conn.customers().deleteAll();
  });
}

void
ThriftClient::createCustomer(th::Customer& customer, int32_t requestSeq) {
  th::CreateRequest req;
  req.__set_header(header(requestSeq));
  req.__set_customer(customer);
  std::string id;
  withConnection([&](ThriftConnection& conn) {
    conn.customers().create(id, req);
  });
  customer.__set_id(std::move(id));
}

void
ThriftClient::listAll(int32_t requestSeq) {
  th::ListAllRequest req;
  req.__set_header(header(requestSeq));
  std::vector<th::Customer> customers;
  withConnection([&](ThriftConnection& conn) {
    conn.customers().listCustomers(customers, req);
  });
  if(customers.size() != _customers.size()) {
    _log.warn("Customers size should be ", _customers.size(), " instead of ", customers.size());
  }
}

void
ThriftClient::getDetails(const th::Customer& customer, int32_t requestSeq) {
  if(customer.id.empty()) {
    throw std::runtime_error(NOT_CREATED);
  }
  th::GetRequest req;
  req.__set_header(header(requestSeq));
  req.__set_id(customer.id);
  th::Customer cust;
  withConnection([&](ThriftConnection& conn) {
    conn.customers().get(cust, req);
  });
  if(cust.id != customer.id) {
    _log.warn("Customer should have ", customer.id, " instead of ", cust.id);
  }
}

void
ThriftClient::consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) {
  th::TestSuite suite;
  // Gather system informations +
  suite.__set_jvm(system.runtime);
  suite.__set_vendor(system.vendor);
  suite.__set_osFamily(system.osName);
  suite.__set_osVersion(system.osVersion);
  suite.__set_cpu(system.cpu);
  suite.__set_memory(system.memory);
  // Gather system informations -
  // Gather test suite informations +
  suite.__set_nbThread(static_cast<int32_t>(_options.nbThread));
  suite.__set_protocol(_protocol);
  if(_options.compression) {
    suite.__set_compression(*_options.compression);
  }
  if(_options.comment) {
    suite.__set_comment(*_options.comment);
  }
  std::vector<th::ClientCall> thCalls;
  thCalls.reserve(calls.size());
  for(const wsbench::client::Call& call : calls) {
    th::ClientCall& thCall = thCalls.emplace_back();
    thCall.__set_requestSeq(call.requestSeq);
    thCall.__set_protocol(call.protocol);
    thCall.__set_method(call.method);
    thCall.__set_clientStart(call.clientStart);
    thCall.__set_clientEnd(call.clientEnd);
    thCall.__set_ok(call.ok);
    if(call.errMsg) {
      thCall.__set_errMsg(*call.errMsg);
    }
  }
  suite.__set_calls(std::move(thCalls));
  suite.__set_mapper(mapper(_options.mapper));
  // Gather test suite informations -
  wsbench::client::HttpConnection conn(wsbench::client::ConnectionConfig{_settings.baseUrl(), _transports});
  auto transport = std::make_shared<anch::rest::ThriftTransport>(conn.client(), STATS_ENDPOINT, PROTOCOL);
  th::StatsServiceClient stats(anch::codec::thriftProtocol(PROTOCOL, transport));
  stats.consolidate(suite);
  stats.purge();
}
// Methods -

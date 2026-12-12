/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/protobufClient.hpp"

#include <stdexcept>

#include "codec/protobuf.hpp"
#include "wsbench/client/dataset.hpp"

namespace wpb = webservicebench;

using wsbench::client::ProtobufClient;

namespace {

  /*! Details of a customer which has not been created */
  constexpr const char* NOT_CREATED = "Customer has no identifier: its creation has failed";

  constexpr const char* CUST_ENDPOINT = "/protobuf/customer";

  constexpr const char* STATS_ENDPOINT = "/protobuf/stats";

  constexpr const char* TEXT_PLAIN = "text/plain";

  wpb::Mapper
  mapper(std::string_view name) {
    if(name == "dozer") {
      return wpb::DOZER;
    }
    if(name == "mapstruct") {
      return wpb::MAPSTRUCT;
    }
    return wpb::MANUAL;
  }

}

// Constructors +
ProtobufClient::ProtobufClient(const wsbench::client::Settings& settings, wsbench::client::TransportFactory transports):
  wsbench::client::PooledTestSuite<wpb::Customer>(settings, std::move(transports), "protobuf") {
  // Nothing to do
}
// Constructors -

// Methods +
std::vector<wpb::Customer>
ProtobufClient::initialize(const std::vector<wsbench::client::Customer>& dataset) {
  openPool();
  std::vector<wpb::Customer> customers;
  customers.reserve(dataset.size());
  for(const wsbench::client::Customer& customer : dataset) {
    customers.push_back(wsbench::client::toProtobuf(customer));
  }
  return customers;
}

void
ProtobufClient::deleteAll() {
  withConnection([](wsbench::client::HttpConnection& conn) {
    conn.client().del(CUST_ENDPOINT).execute();
  });
}

void
ProtobufClient::createCustomer(wpb::Customer& customer, int32_t requestSeq) {
  anch::rest::Response res = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().post(CUST_ENDPOINT)
      .header(anch::rest::header::ACCEPT, TEXT_PLAIN)
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .body<anch::codec::Protobuf>(customer)
      .send();
  });
  if(res.getStatus() != anch::rest::Status::CREATED) {
    throw anch::rest::HttpError(std::move(res));
  }
  customer.set_id(res.content());
}

void
ProtobufClient::listAll(int32_t requestSeq) {
  wpb::ListAllResponse res = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().get(CUST_ENDPOINT)
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .accept<anch::codec::Protobuf>()
      .as<wpb::ListAllResponse>();
  });
  if(static_cast<std::size_t>(res.customers_size()) != _customers.size()) {
    _log.warn("Customers size should be ", _customers.size(), " instead of ", res.customers_size());
  }
}

void
ProtobufClient::getDetails(const wpb::Customer& customer, int32_t requestSeq) {
  if(customer.id().empty()) {
    throw std::runtime_error(NOT_CREATED);
  }
  wpb::Customer cust = withConnection([&](wsbench::client::HttpConnection& conn) {
    return conn.client().get(std::string(CUST_ENDPOINT) + "/{id}", customer.id())
      .header("request_seq", std::to_string(requestSeq))
      .header("mapper", wsbench::client::mapperHeader(_options.mapper))
      .accept<anch::codec::Protobuf>()
      .as<wpb::Customer>();
  });
  if(cust.id() != customer.id()) {
    _log.warn("Customer should have ", customer.id(), " instead of ", cust.id());
  }
}

void
ProtobufClient::consolidateStats(const wsbench::client::SystemInfo& system, const std::vector<wsbench::client::Call>& calls) {
  wpb::TestSuite suite;
  // Gather system informations +
  suite.set_jvm(system.runtime);
  suite.set_vendor(system.vendor);
  suite.set_osfamily(system.osName);
  suite.set_osversion(system.osVersion);
  suite.set_cpu(system.cpu);
  suite.set_memory(system.memory);
  // Gather system informations -
  // Gather test suite informations +
  suite.set_nbthread(static_cast<int32_t>(_options.nbThread));
  suite.set_protocol(_protocol);
  if(_options.compression) {
    suite.set_compression(*_options.compression);
  }
  if(_options.comment) {
    suite.set_comment(*_options.comment);
  }
  for(const wsbench::client::Call& call : calls) {
    wpb::TestSuite::ClientCall* pbCall = suite.add_calls();
    pbCall->set_requestseq(call.requestSeq);
    pbCall->set_protocol(call.protocol);
    pbCall->set_method(call.method);
    pbCall->set_clientstart(call.clientStart);
    pbCall->set_clientend(call.clientEnd);
    pbCall->set_ok(call.ok);
    if(call.errMsg) {
      pbCall->set_errmsg(*call.errMsg);
    }
  }
  suite.set_mapper(mapper(_options.mapper));
  // Gather test suite informations -
  withConnection([&suite](wsbench::client::HttpConnection& conn) {
    conn.client().put(STATS_ENDPOINT).body<anch::codec::Protobuf>(suite).execute();
    conn.client().del(STATS_ENDPOINT).execute();
  });
}
// Methods -

/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include <atomic>
#include <cstdlib>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "CustomerService.h"
#include "StatsService.h"
#include "codec/json.hpp"
#include "codec/protobuf.hpp"
#include "conf/configuration.hpp"
#include "rest/api.hpp"
#include "rest/body.hpp"
#include "rest/httpException.hpp"
#include "rest/thriftRpc.hpp"
#include "ut/assert.hpp"
#include "ut/unit.hpp"
#include "wsbench/client/dataset.hpp"
#include "wsbench/client/protobufClient.hpp"
#include "wsbench/client/restClient.hpp"
#include "wsbench/client/thriftClient.hpp"

namespace th = wsbench::thrift;
namespace wpb = webservicebench;

using anch::rest::Request;
using anch::rest::Response;
using anch::rest::Status;

namespace {

  constexpr uint32_t NB_THREAD = 4;

  /*! Number of customers: test data set is copied several times */
  constexpr std::size_t NB_CUSTOMERS = 40;

  // Mock server +
  /*! Customers and statistics received by the mock server for one protocol */
  template<typename C, typename S>
  struct Store {
    std::mutex mutex;
    std::map<std::string, C> customers;
    std::size_t next = 0;
    std::multiset<std::string> calls; // <method>-<request_seq>
    std::set<std::string> mappers;
    std::optional<S> suite;
    std::size_t purges = 0;
    std::size_t deletions = 0;

    std::string
    add(C customer, const std::string& seq) {
      std::lock_guard<std::mutex> lock(mutex);
      std::string id = "id-" + std::to_string(++next);
      setId(customer, id);
      customers.emplace(id, std::move(customer));
      calls.insert("create-" + seq);
      return id;
    }

    std::vector<C>
    list(const std::string& seq) {
      std::lock_guard<std::mutex> lock(mutex);
      calls.insert("list-" + seq);
      std::vector<C> res;
      for(const auto& [id, customer] : customers) {
	res.push_back(customer);
      }
      return res;
    }

    std::optional<C>
    get(const std::string& id, const std::string& seq) {
      std::lock_guard<std::mutex> lock(mutex);
      calls.insert("get-" + seq);
      auto iter = customers.find(id);
      if(iter == customers.end()) {
	return std::nullopt;
      }
      return iter->second;
    }

    void
    clear() {
      std::lock_guard<std::mutex> lock(mutex);
      customers.clear();
      ++deletions;
    }

    void
    mapper(std::string name) {
      std::lock_guard<std::mutex> lock(mutex);
      mappers.insert(std::move(name));
    }

    static void setId(wsbench::client::Customer& customer, const std::string& id) { customer.id = id; }
    static void setId(wpb::Customer& customer, const std::string& id) { customer.set_id(id); }
    static void setId(th::Customer& customer, const std::string& id) { customer.__set_id(id); }
  };

  Store<wsbench::client::Customer, wsbench::client::TestSuite> restStore;

  Store<wpb::Customer, wpb::TestSuite> protobufStore;

  Store<th::Customer, th::TestSuite> thriftStore;

  /*! REST creation answers 500 (http-errors test) */
  std::atomic<bool> failCreation = false;

  std::string
  header(const Request& request, std::string_view name) {
    return std::string(request.getHeaders().get(name).value_or(""));
  }

  class CustomerHandler: public th::CustomerServiceIf {
  public:
    void listCustomers(std::vector<th::Customer>& result, const th::ListAllRequest& request) override {
      result = thriftStore.list(std::to_string(request.header.requestSeq));
      thriftStore.mapper(th::to_string(request.header.mapper));
    }

    void get(th::Customer& result, const th::GetRequest& request) override {
      std::optional<th::Customer> customer = thriftStore.get(request.id, std::to_string(request.header.requestSeq));
      if(!customer) {
	th::CustomerException error;
	error.__set_code(th::ErrorCode::NOT_FOUND);
	error.__set_message("Customer " + request.id + " has not been found");
	throw error;
      }
      result = *customer;
    }

    void create(std::string& result, const th::CreateRequest& request) override {
      result = thriftStore.add(request.customer, std::to_string(request.header.requestSeq));
    }

    void deleteAll() override {
      thriftStore.clear();
    }
  };

  class StatsHandler: public th::StatsServiceIf {
  public:
    void consolidate(const th::TestSuite& test) override {
      std::lock_guard<std::mutex> lock(thriftStore.mutex);
      thriftStore.suite = test;
    }

    void purge() override {
      std::lock_guard<std::mutex> lock(thriftStore.mutex);
      ++thriftStore.purges;
    }
  };

  std::unique_ptr<anch::rest::Api>
  makeApi() {
    auto api = std::make_unique<anch::rest::Api>();
    anch::codec::Json::options(anch::codec::Side::SERVER).deserialize_ignore_unknown_field = true;

    // RESTful +
    api->get("/rest/customer", [](const Request& request) {
      restStore.mapper(header(request, "mapper"));
      return restStore.list(header(request, "request_seq"));
    }).produces<anch::codec::Json>();
    api->get("/rest/customer/{id}", [](const Request& request, std::string id) {
      std::optional<wsbench::client::Customer> customer = restStore.get(id, header(request, "request_seq"));
      if(!customer) {
	throw anch::rest::HttpException(Status::NOT_FOUND, "Customer " + id + " has not been found");
      }
      return *customer;
    }).produces<anch::codec::Json>();
    api->post("/rest/customer", [](const Request& request, anch::rest::Body<wsbench::client::Customer> customer) {
      if(failCreation) {
	throw anch::rest::HttpException(Status::INTERNAL_SERVER_ERROR, "Creation is broken");
      }
      return Response(Status::CREATED).contentType("text/plain").body(restStore.add(*customer, header(request, "request_seq")));
    }).consumes<anch::codec::Json>();
    api->del("/rest/customer", []() { restStore.clear(); }).status(Status::OK);
    api->put("/rest/stats", [](anch::rest::Body<wsbench::client::TestSuite> test) {
      std::lock_guard<std::mutex> lock(restStore.mutex);
      restStore.suite = std::move(*test);
    }).consumes<anch::codec::Json>().status(Status::CREATED);
    api->del("/rest/stats", []() {
      std::lock_guard<std::mutex> lock(restStore.mutex);
      ++restStore.purges;
    });
    // RESTful -

    // Protocol Buffers +
    api->get("/protobuf/customer", [](const Request& request) {
      protobufStore.mapper(header(request, "mapper"));
      wpb::ListAllResponse response;
      for(wpb::Customer& customer : protobufStore.list(header(request, "request_seq"))) {
	*response.add_customers() = std::move(customer);
      }
      return response;
    }).produces<anch::codec::Protobuf>();
    api->get("/protobuf/customer/{id}", [](const Request& request, std::string id) {
      std::optional<wpb::Customer> customer = protobufStore.get(id, header(request, "request_seq"));
      if(!customer) {
	throw anch::rest::HttpException(Status::NOT_FOUND, "Customer " + id + " has not been found");
      }
      return *customer;
    }).produces<anch::codec::Protobuf>();
    api->post("/protobuf/customer", [](const Request& request, anch::rest::Body<wpb::Customer> customer) {
      return Response(Status::CREATED).contentType("text/plain").body(protobufStore.add(*customer, header(request, "request_seq")));
    }).consumes<anch::codec::Protobuf>();
    api->del("/protobuf/customer", []() { protobufStore.clear(); }).status(Status::OK);
    api->put("/protobuf/stats", [](anch::rest::Body<wpb::TestSuite> test) {
      std::lock_guard<std::mutex> lock(protobufStore.mutex);
      protobufStore.suite = *test;
    }).consumes<anch::codec::Protobuf>().status(Status::CREATED);
    api->del("/protobuf/stats", []() {
      std::lock_guard<std::mutex> lock(protobufStore.mutex);
      ++protobufStore.purges;
    });
    // Protocol Buffers -

    // Thrift +
    anch::rest::installThrift(*api, "/thrift/customer", std::make_shared<th::CustomerServiceProcessor>(std::make_shared<CustomerHandler>()));
    anch::rest::installThrift(*api, "/thrift/statistics", std::make_shared<th::StatsServiceProcessor>(std::make_shared<StatsHandler>()));
    // Thrift -

    api->validate();
    return api;
  }

  std::unique_ptr<anch::rest::Api> api;
  // Mock server -

  // In-memory transport +
  /*! Transports created by the factory */
  std::atomic<std::size_t> transportsCount = 0;

  /*! Customer creations raise a transport error (transport-errors test) */
  std::atomic<bool> brokenTransport = false;

  /*! Transport which sends requests to the mock server */
  class ApiTransport: public anch::rest::Transport {
  public:
    Response send(const std::string& url, const Request& request) override {
      anch::ut::assertThat(url.starts_with("http://localhost:8080/"), "Unexpected URL {}", url);
      if(brokenTransport && request.getMethod() == anch::rest::Method::POST) {
	throw anch::rest::TransportError("Connection refused");
      }
      Request forward(request.getMethod(), request.getPath());
      for(const auto& [name, value] : request.getQueryParameters()) {
	forward.addQueryParameter(name, value);
      }
      for(const auto& [name, values] : request.getHeaders()) {
	for(const std::string& value : values) {
	  forward.getHeaders().add(name, value);
	}
      }
      if(request.hasBody()) {
	std::istream& input = request.getBody();
	forward.setBody(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()));
      }
      return api->handle(forward);
    }
  };

  wsbench::client::TransportFactory
  transports() {
    return []() -> std::unique_ptr<anch::rest::Transport> {
      ++transportsCount;
      return std::make_unique<ApiTransport>();
    };
  }
  // In-memory transport -

  // Helpers +
  wsbench::client::Settings settings;

  std::vector<wsbench::client::Customer>
  dataset() {
    std::vector<wsbench::client::Customer> base = wsbench::client::loadDataSet("data_set_test.json");
    std::vector<wsbench::client::Customer> customers;
    while(customers.size() < NB_CUSTOMERS) {
      customers.push_back(base[customers.size() % base.size()]);
    }
    return customers;
  }

  wsbench::client::RunOptions
  runOptions(std::string mapper) {
    wsbench::client::RunOptions options;
    options.nbThread = NB_THREAD;
    options.compression = "gzip";
    options.comment = "unit tests";
    options.mapper = std::move(mapper);
    return options;
  }

  /*! Check request sequences of each method: 1 to NB_CUSTOMERS */
  void
  checkServerCalls(const std::multiset<std::string>& calls) {
    anch::ut::assertThat(calls.size() == 3 * NB_CUSTOMERS, "Server should have received {} calls instead of {}", 3 * NB_CUSTOMERS, calls.size());
    for(const char* method : {"create", "list", "get"}) {
      for(std::size_t seq = 1 ; seq <= NB_CUSTOMERS ; ++seq) {
	const std::string key = std::string(method) + '-' + std::to_string(seq);
	anch::ut::assertThat(calls.count(key) == 1, "Server should have received {} once", key);
      }
    }
  }

  struct CallView {
    int32_t seq;
    std::string protocol;
    std::string method;
    int64_t start;
    int64_t end;
    bool ok;
    std::string errMsg;
  };

  /*! Check client calls sent to the server */
  void
  checkClientCalls(const std::vector<CallView>& calls, const std::string& protocol, bool ok) {
    anch::ut::assertThat(calls.size() == 3 * NB_CUSTOMERS, "Test suite should have {} calls instead of {}", 3 * NB_CUSTOMERS, calls.size());
    std::multiset<std::string> keys;
    for(const CallView& call : calls) {
      anch::ut::assertThat(call.protocol == protocol, "Call protocol should be {} instead of {}", protocol, call.protocol);
      anch::ut::assertThat(call.start > 0 && call.start <= call.end, "Invalid call timestamps {} - {}", call.start, call.end);
      if(ok) {
	anch::ut::assertThat(call.ok, "Call {}-{} has failed: {}", call.method, call.seq, call.errMsg);
      }
      keys.insert(call.method + '-' + std::to_string(call.seq));
    }
    checkServerCalls(keys);
  }

  std::vector<CallView>
  view(const wsbench::client::TestSuite& suite) {
    std::vector<CallView> calls;
    for(const wsbench::client::Call& call : suite.calls) {
      calls.push_back({call.requestSeq, call.protocol, call.method, call.clientStart, call.clientEnd, call.ok, call.errMsg.value_or("")});
    }
    return calls;
  }
  // Helpers -

  // Tests +
  void
  testDataSet() {
    std::vector<wsbench::client::Customer> customers = wsbench::client::loadDataSet("data_set_test.json");
    anch::ut::assertThat(customers.size() == 2, "Data set should have 2 customers instead of {}", customers.size());
    const wsbench::client::Customer& rosie = customers[0];
    anch::ut::assertTrue(!rosie.id, "Data set customer should not have identifier");
    anch::ut::assertThat(rosie.firstName == "Rosie" && rosie.lastName == "Vinson", "Unexpected name {} {}", rosie.firstName, rosie.lastName);
    anch::ut::assertTrue(rosie.birthDate && *rosie.birthDate == anch::date::Date(1951, 12, 5), "Unexpected birth date");
    anch::ut::assertTrue(rosie.address && rosie.address->zipCode == "3739" && rosie.address->lines.size() == 1, "Unexpected address");
    anch::ut::assertTrue(rosie.phones.size() == 2 && rosie.phones[1].type == wsbench::client::PhoneType::MOBILE, "Unexpected phones");

    // 1951-12-05T00:00:00Z, as Java client
    anch::ut::assertThat(wsbench::client::toMillis(rosie.birthDate) == -570412800000, "Unexpected timestamp {}", wsbench::client::toMillis(rosie.birthDate));
    anch::ut::assertTrue(wsbench::client::toMillis(std::nullopt) == 0, "Absent date should be 0");

    th::Customer thrift = wsbench::client::toThrift(rosie);
    anch::ut::assertTrue(thrift.firstName == "Rosie" && thrift.birthDate == -570412800000 && thrift.email == "rosievinson@emtrak.com",
			 "Unexpected Thrift customer");
    anch::ut::assertTrue(thrift.address.city == "Crucible" && thrift.address.country == "Ethiopia" && thrift.address.zipCode == "3739",
			 "Unexpected Thrift address");
    anch::ut::assertTrue(thrift.phones.size() == 2 && thrift.phones[0].type == th::PhoneType::LANDLINE
			 && thrift.phones[1].type == th::PhoneType::MOBILE && thrift.phones[1].number == "+1 (965) 407-3838",
			 "Unexpected Thrift phones");

    wpb::Customer protobuf = wsbench::client::toProtobuf(rosie);
    anch::ut::assertTrue(protobuf.lastname() == "Vinson" && protobuf.birthdate() == -570412800000 && protobuf.id().empty(),
			 "Unexpected Protocol Buffers customer");
    anch::ut::assertTrue(protobuf.address().lines_size() == 1 && protobuf.address().lines(0) == "870 Temple Court",
			 "Unexpected Protocol Buffers address");
    anch::ut::assertTrue(protobuf.phones_size() == 2 && protobuf.phones(1).type() == wpb::Customer::Phone::MOBILE,
			 "Unexpected Protocol Buffers phones");
  }

  void
  testSettings() {
    ::setenv("WSBENCH_HOST", "bench.local", 1);
    ::setenv("WSBENCH_CPU", "Test CPU", 1);
    anch::conf::Configuration::loader().name("wsbench-client").load();
    wsbench::client::Settings read = wsbench::client::Settings::read(anch::conf::Configuration::inst());
    anch::ut::assertThat(read.host == "bench.local" && read.port == 8080, "Unexpected server {}:{}", read.host, read.port);
    anch::ut::assertThat(read.baseUrl() == "http://bench.local:8080", "Unexpected base URL {}", read.baseUrl());
    anch::ut::assertThat(read.cpu == "Test CPU" && read.memory == "8GB", "Unexpected hardware {} {}", read.cpu, read.memory);
    anch::ut::assertThat(read.dataset == "data_set.json", "Unexpected data set {}", read.dataset);
    anch::ut::assertTrue(read.timeout == std::chrono::milliseconds(30000), "Unexpected timeout");
    anch::ut::assertTrue(wsbench::client::mapperHeader("dozer") == "DOZER" && wsbench::client::mapperHeader("mapstruct") == "MAPSTRUCT"
			 && wsbench::client::mapperHeader("manual") == "MANUAL", "Unexpected mapper header");
    anch::ut::assertTrue(wsbench::client::isMapper("manual") && !wsbench::client::isMapper("MANUAL"), "Unexpected mapper check");
  }

  void
  testRest() {
    wsbench::client::RestClient client(settings, transports());
    client.run(runOptions("dozer"), dataset());
    anch::ut::assertTrue(restStore.customers.empty() && restStore.deletions == 2, "Customers should have been deleted twice");
    anch::ut::assertTrue(restStore.purges == 1, "Server statistics should have been purged");
    anch::ut::assertTrue(restStore.mappers == std::set<std::string>{"DOZER"}, "mapper header should be DOZER");
    anch::ut::assertTrue(restStore.next == NB_CUSTOMERS, "Every customers should have been created");
    checkServerCalls(restStore.calls);
    anch::ut::assertTrue(restStore.suite.has_value(), "Test suite has not been consolidated");
    const wsbench::client::TestSuite& suite = *restStore.suite;
    anch::ut::assertThat(suite.protocol == "rest" && suite.nbThread == NB_THREAD && suite.mapper == "DOZER",
			 "Unexpected test suite {} {} {}", suite.protocol, suite.nbThread, suite.mapper);
    anch::ut::assertTrue(suite.compression == "gzip" && suite.comment == "unit tests", "Unexpected compression or comment");
    anch::ut::assertTrue(suite.vendor == "AnCH Framework" && !suite.jvm.empty() && !suite.osFamily.empty(), "Unexpected system informations");
    checkClientCalls(view(suite), "rest", true);
    anch::ut::assertThat(transportsCount <= NB_THREAD, "{} transports should have been created at most instead of {}", NB_THREAD, transportsCount.load());
  }

  void
  testProtobuf() {
    wsbench::client::ProtobufClient client(settings, transports());
    client.run(runOptions("mapstruct"), dataset());
    anch::ut::assertTrue(protobufStore.customers.empty() && protobufStore.deletions == 2, "Customers should have been deleted twice");
    anch::ut::assertTrue(protobufStore.purges == 1, "Server statistics should have been purged");
    anch::ut::assertTrue(protobufStore.mappers == std::set<std::string>{"MAPSTRUCT"}, "mapper header should be MAPSTRUCT");
    checkServerCalls(protobufStore.calls);
    anch::ut::assertTrue(protobufStore.suite.has_value(), "Test suite has not been consolidated");
    const wpb::TestSuite& suite = *protobufStore.suite;
    anch::ut::assertTrue(suite.protocol() == "protobuf" && suite.nbthread() == NB_THREAD && suite.mapper() == wpb::MAPSTRUCT,
			 "Unexpected test suite");
    anch::ut::assertTrue(suite.compression() == "gzip" && suite.comment() == "unit tests", "Unexpected compression or comment");
    std::vector<CallView> calls;
    for(const wpb::TestSuite::ClientCall& call : suite.calls()) {
      calls.push_back({call.requestseq(), call.protocol(), call.method(), call.clientstart(), call.clientend(), call.ok(), call.errmsg()});
    }
    checkClientCalls(calls, "protobuf", true);
  }

  void
  testThrift() {
    wsbench::client::ThriftClient client(settings, transports());
    client.run(runOptions("manual"), dataset());
    anch::ut::assertTrue(thriftStore.customers.empty() && thriftStore.deletions == 2, "Customers should have been deleted twice");
    anch::ut::assertTrue(thriftStore.purges == 1, "Server statistics should have been purged");
    anch::ut::assertTrue(thriftStore.mappers == std::set<std::string>{"MANUAL"}, "Thrift header mapper should be MANUAL");
    checkServerCalls(thriftStore.calls);
    anch::ut::assertTrue(thriftStore.suite.has_value(), "Test suite has not been consolidated");
    const th::TestSuite& suite = *thriftStore.suite;
    anch::ut::assertTrue(suite.protocol == "thrift" && suite.nbThread == NB_THREAD && suite.mapper == th::Mapper::MANUAL,
			 "Unexpected test suite");
    anch::ut::assertTrue(suite.compression == "gzip" && suite.comment == "unit tests", "Unexpected compression or comment");
    std::vector<CallView> calls;
    for(const th::ClientCall& call : suite.calls) {
      calls.push_back({call.requestSeq, call.protocol, call.method, call.clientStart, call.clientEnd, call.ok, call.errMsg});
    }
    checkClientCalls(calls, "thrift", true);
  }

  void
  testHttpErrors() {
    failCreation = true;
    wsbench::client::RestClient client(settings, transports());
    client.run(runOptions("manual"), dataset());
    anch::ut::assertTrue(restStore.suite.has_value(), "Test suite has not been consolidated");
    std::size_t creations = 0;
    std::size_t gets = 0;
    for(const wsbench::client::Call& call : restStore.suite->calls) {
      if(call.method == "create") {
	anch::ut::assertThat(!call.ok && call.errMsg && call.errMsg->starts_with("<500> "), "Creation should have failed with 500: {}",
			     call.errMsg.value_or(""));
	++creations;
      } else if(call.method == "get") {
	anch::ut::assertThat(!call.ok && call.errMsg == "Customer has no identifier: its creation has failed",
			     "Details should have failed without identifier: {}", call.errMsg.value_or(""));
	++gets;
      } else {
	anch::ut::assertThat(call.ok, "List should be OK: {}", call.errMsg.value_or(""));
      }
    }
    anch::ut::assertTrue(creations == NB_CUSTOMERS && gets == NB_CUSTOMERS, "Every creations and details should have been recorded");
    anch::ut::assertThat(transportsCount <= NB_THREAD, "HTTP errors should not drop connections: {} transports", transportsCount.load());
  }

  void
  testTransportErrors() {
    brokenTransport = true;
    wsbench::client::ProtobufClient client(settings, transports());
    client.run(runOptions("manual"), dataset());
    anch::ut::assertTrue(protobufStore.suite.has_value(), "Test suite has not been consolidated");
    std::size_t failures = 0;
    for(const wpb::TestSuite::ClientCall& call : protobufStore.suite->calls()) {
      if(call.method() == "create") {
	anch::ut::assertThat(!call.ok() && call.errmsg() == "Connection refused", "Creation should have failed: {}", call.errmsg());
	++failures;
      }
    }
    anch::ut::assertTrue(failures == NB_CUSTOMERS, "Every creations should have failed");
    // Each failed creation drops its connection
    anch::ut::assertThat(transportsCount > NB_CUSTOMERS, "Connections should have been dropped: {} transports", transportsCount.load());
  }
  // Tests -

  void
  startServer() {
    api = makeApi();
  }

  void
  stopServer() {
    api.reset();
  }

}

void
anch::ut::setup(anch::ut::UnitTests& tests) {
  tests
    .name("webservices-bench C++ client")
    .description("Data set and every protocol test suite against a mock server (anch::rest::Api), through an in-memory transport")
    .initialize(startServer)
    .uninitialize(stopServer)
    .add("dataset", testDataSet)
    .add("settings", testSettings)
    .add("rest", testRest)
    .add("protobuf", testProtobuf)
    .add("thrift", testThrift)
    .add("http-errors", testHttpErrors)
    .add("transport-errors", testTransportErrors);
}

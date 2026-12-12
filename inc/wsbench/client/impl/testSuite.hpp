/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include <atomic>
#include <chrono>
#include <utility>

#include "log/loggerFactory.hpp"
#include "rest/httpError.hpp"
#include "threadPool.hpp"

namespace wsbench::client {

  // Constructors +
  template<typename T>
  ClientTestSuite<T>::ClientTestSuite(const wsbench::client::Settings& settings,
				      wsbench::client::TransportFactory transports,
				      std::string protocol):
    _settings(settings),
    _transports(std::move(transports)),
    _protocol(std::move(protocol)),
    _options(),
    _customers(),
    _log(anch::log::LoggerFactory::getLogger("wsbench::client")),
    _calls(),
    _mutex() {
    // Nothing to do
  }
  // Constructors -

  // Methods +
  template<typename T>
  void
  ClientTestSuite<T>::run(const wsbench::client::RunOptions& options, const std::vector<wsbench::client::Customer>& dataset) {
    // Initialization +
    _log.info("Initialization of ", _protocol, " test suite with ", options.nbThread, " simultaneous calls");
    _options = options;
    _calls.clear();
    _calls.reserve(dataset.size() * 3);
    _customers = initialize(dataset);
    deleteAll();
    _log.info("Found ", _customers.size(), " customers in data set");
    // Initialization -

    _log.info("Customers creation");
    executeStep("create", [this](T& customer, int32_t seq) { createCustomer(customer, seq); });

    _log.info("List all");
    executeStep("list", [this](T&, int32_t seq) { listAll(seq); });

    _log.info("Get details");
    executeStep("get", [this](T& customer, int32_t seq) { getDetails(customer, seq); });

    std::size_t errors = 0;
    for(const wsbench::client::Call& call : _calls) {
      if(!call.ok) {
	++errors;
      }
    }
    if(errors != 0) {
      _log.warn(errors, " calls on ", _calls.size(), " have failed");
    }

    _log.info("Consolidate statistics");
    consolidateStats(wsbench::client::SystemInfo::gather(_settings), _calls);
    deleteAll();
    _log.info("Test suite is done");
  }

  template<typename T>
  template<typename F>
  void
  ClientTestSuite<T>::executeStep(std::string_view method, F test) {
    std::atomic<int32_t> seq(1);
    // Tasks are added before pool start, as Java client pausable thread pool executor
    anch::ThreadPool pool(_options.nbThread);
    for(T& customer : _customers) {
      pool.add([this, &seq, &test, &customer, method]() {
	wsbench::client::Call call;
	call.protocol = _protocol;
	call.method = method;
	call.requestSeq = seq.fetch_add(1);
	call.clientStart = wsbench::client::now();
	try {
	  test(customer, call.requestSeq);
	  call.ok = true;
	} catch(const std::exception& error) {
	  call.errMsg = errorMessage(error);
	}
	call.clientEnd = wsbench::client::now();
	if(!call.ok) {
	  _log.debug("Call ", call.method, '-', call.requestSeq, " has failed: ", *call.errMsg);
	}
	std::lock_guard<std::mutex> lock(_mutex);
	_calls.push_back(std::move(call));
      });
    }
    pool.start();
    pool.awaitTermination(std::chrono::minutes(10));
  }

  template<typename T>
  std::string
  ClientTestSuite<T>::errorMessage(const std::exception& error) {
    if(const anch::rest::HttpError* http = dynamic_cast<const anch::rest::HttpError*>(&error); http != nullptr) {
      return "<" + std::to_string(anch::rest::code(http->getResponse().getStatus())) + "> " + http->getResponse().content();
    }
    return error.what();
  }
  // Methods -

  // PooledTestSuite +
  template<typename T, typename C>
  void
  PooledTestSuite<T,C>::openPool() {
    wsbench::client::ConnectionConfig config{this->_settings.baseUrl(), this->_transports};
    _pool = std::make_unique<anch::ResourcePool<C, wsbench::client::ConnectionConfig>>(config,
										       this->_options.nbThread,
										       0,
										       this->_settings.timeout);
  }

  template<typename T, typename C>
  template<typename F>
  decltype(auto)
  PooledTestSuite<T,C>::withConnection(F&& func) {
    anch::PoolableResource<C> connection = _pool->borrowResource();
    try {
      return std::forward<F>(func)(connection.get());
    } catch(const std::exception& error) {
      if(!C::keepAfter(error)) {
	connection.get().invalidate();
      }
      throw;
    }
  }
  // PooledTestSuite -

}

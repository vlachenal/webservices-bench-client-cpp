/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "date/date.hpp"
#include "mapping.hpp"

/*! \brief webservices-bench C++ client */
namespace wsbench::client {

  /*!
   * \brief Phone type
   *
   * \author Vincent Lachenal
   */
  enum class PhoneType: int16_t {
    /*! Landline phone */
    LANDLINE = 1,
    /*! Mobile phone */
    MOBILE = 2
  };

  /*!
   * \brief Phone (data set and RESTful API)
   *
   * \author Vincent Lachenal
   */
  struct Phone {
    /*! Phone type */
    PhoneType type = PhoneType::LANDLINE;
    /*! Phone number */
    std::string number;
  };

  /*!
   * \brief Address (data set and RESTful API)
   *
   * \author Vincent Lachenal
   */
  struct Address {
    /*! Lines */
    std::vector<std::string> lines;
    /*! ZIP code */
    std::string zipCode;
    /*! City */
    std::string city;
    /*! Country */
    std::string country;
  };

  /*!
   * \brief Customer (data set and RESTful API)
   *
   * \author Vincent Lachenal
   */
  struct Customer {
    /*! Identifier (set by server on creation) */
    std::optional<std::string> id;
    /*! First name */
    std::string firstName;
    /*! Last name */
    std::string lastName;
    /*! Birth date */
    std::optional<anch::date::Date> birthDate;
    /*! Email address */
    std::optional<std::string> email;
    /*! Address */
    std::optional<wsbench::client::Address> address;
    /*! Phones */
    std::vector<wsbench::client::Phone> phones;
  };

  /*!
   * \brief Client call statistics (RESTful API)
   *
   * Protocol Buffers and Thrift test suites convert calls to their own messages.
   *
   * \author Vincent Lachenal
   */
  struct Call {
    /*! Request sequence */
    int32_t requestSeq = -1;
    /*! Protocol */
    std::string protocol;
    /*! Called method ( \c create , \c list or \c get ) */
    std::string method;
    /*! Client start timestamp ( \c std::chrono::steady_clock nanoseconds, as Java \c System.nanoTime() ) */
    int64_t clientStart = -1;
    /*! Client end timestamp ( \c std::chrono::steady_clock nanoseconds) */
    int64_t clientEnd = -1;
    /*! Call status */
    bool ok = false;
    /*! Error message */
    std::optional<std::string> errMsg;
  };

  /*!
   * \brief Test suite (RESTful API)
   *
   * \author Vincent Lachenal
   */
  struct TestSuite {
    /*! Number of simultaneous calls */
    int32_t nbThread = 0;
    /*! HTTP compression */
    std::optional<std::string> compression;
    /*! Client CPU */
    std::string cpu;
    /*! Client memory */
    std::string memory;
    /*! Client runtime (Java client: JVM version) */
    std::string jvm;
    /*! Client runtime vendor (Java client: JVM vendor) */
    std::string vendor;
    /*! Client OS family */
    std::string osFamily;
    /*! Client OS version */
    std::string osVersion;
    /*! Protocol */
    std::string protocol;
    /*! Test suite comment */
    std::optional<std::string> comment;
    /*! Client calls */
    std::vector<wsbench::client::Call> calls;
    /*! Mapper ( \c MANUAL , \c DOZER or \c MAPSTRUCT ) */
    std::string mapper;
  };

}

// Descriptions (JSON keys, as Java client) +
template<>
struct anch::ScalarMapping<wsbench::client::PhoneType> {
  static constexpr std::array values{
    anch::ScalarValue<wsbench::client::PhoneType>{wsbench::client::PhoneType::LANDLINE, "LANDLINE"},
    anch::ScalarValue<wsbench::client::PhoneType>{wsbench::client::PhoneType::MOBILE, "MOBILE"}
  };
};

template<>
struct anch::Mapping<wsbench::client::Phone> {
  static void
  registerObject(anch::ObjectMapper<wsbench::client::Phone> auto& mapper) {
    mapper
      .registerField("type", &wsbench::client::Phone::type)
      .registerField("number", &wsbench::client::Phone::number);
  }
};

template<>
struct anch::Mapping<wsbench::client::Address> {
  static void
  registerObject(anch::ObjectMapper<wsbench::client::Address> auto& mapper) {
    mapper
      .registerField("lines", &wsbench::client::Address::lines)
      .registerField("zip_code", &wsbench::client::Address::zipCode)
      .registerField("city", &wsbench::client::Address::city)
      .registerField("country", &wsbench::client::Address::country);
  }
};

template<>
struct anch::Mapping<wsbench::client::Customer> {
  static void
  registerObject(anch::ObjectMapper<wsbench::client::Customer> auto& mapper) {
    mapper
      .registerField("id", &wsbench::client::Customer::id)
      .registerField("first_name", &wsbench::client::Customer::firstName)
      .registerField("last_name", &wsbench::client::Customer::lastName)
      .registerField("birth_date", &wsbench::client::Customer::birthDate)
      .registerField("email", &wsbench::client::Customer::email)
      .registerField("address", &wsbench::client::Customer::address)
      .registerField("phones", &wsbench::client::Customer::phones);
  }
};

template<>
struct anch::Mapping<wsbench::client::Call> {
  static void
  registerObject(anch::ObjectMapper<wsbench::client::Call> auto& mapper) {
    mapper
      .registerField("request_seq", &wsbench::client::Call::requestSeq)
      .registerField("protocol", &wsbench::client::Call::protocol)
      .registerField("method", &wsbench::client::Call::method)
      .registerField("client_start", &wsbench::client::Call::clientStart)
      .registerField("client_end", &wsbench::client::Call::clientEnd)
      .registerField("ok", &wsbench::client::Call::ok)
      .registerField("err_msg", &wsbench::client::Call::errMsg);
  }
};

template<>
struct anch::Mapping<wsbench::client::TestSuite> {
  static void
  registerObject(anch::ObjectMapper<wsbench::client::TestSuite> auto& mapper) {
    mapper
      .registerField("nb_thread", &wsbench::client::TestSuite::nbThread)
      .registerField("compression", &wsbench::client::TestSuite::compression)
      .registerField("cpu", &wsbench::client::TestSuite::cpu)
      .registerField("memory", &wsbench::client::TestSuite::memory)
      .registerField("jvm", &wsbench::client::TestSuite::jvm)
      .registerField("vendor", &wsbench::client::TestSuite::vendor)
      .registerField("os_family", &wsbench::client::TestSuite::osFamily)
      .registerField("os_version", &wsbench::client::TestSuite::osVersion)
      .registerField("protocol", &wsbench::client::TestSuite::protocol)
      .registerField("comment", &wsbench::client::TestSuite::comment)
      .registerField("calls", &wsbench::client::TestSuite::calls)
      .registerField("mapper", &wsbench::client::TestSuite::mapper);
  }
};
// Descriptions -

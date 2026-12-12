/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include "customer.pb.h"
#include "customer_types.h"
#include "date/date.hpp"
#include "wsbench/client/dto.hpp"

namespace wsbench::client {

  /*!
   * Load data set (JSON array of customers, as Java client: generated with https://www.json-generator.com/)
   *
   * \param path the data set file
   *
   * \return the customers
   *
   * \throw std::runtime_error when file can not be read
   * \throw anch::json::MappingError on invalid content
   */
  std::vector<wsbench::client::Customer> loadDataSet(const std::filesystem::path& path);

  /*!
   * Birth date in milliseconds since epoch (Thrift and Protocol Buffers APIs).\n
   * Date is the start of the day in UTC, as Java client (Jackson parses dates in UTC).
   *
   * \param date the date
   *
   * \return the timestamp (\c 0 for absent date)
   */
  int64_t toMillis(const std::optional<anch::date::Date>& date);

  /*!
   * Convert data set customer to Thrift customer
   *
   * \param customer the customer
   *
   * \return the Thrift customer
   */
  wsbench::thrift::Customer toThrift(const wsbench::client::Customer& customer);

  /*!
   * Convert data set customer to Protocol Buffers customer
   *
   * \param customer the customer
   *
   * \return the Protocol Buffers customer
   */
  webservicebench::Customer toProtobuf(const wsbench::client::Customer& customer);

}

/*
 * Copyright © 2017 Vincent Lachenal
 * This work is free. You can redistribute it and/or modify it under the
 * terms of the Do What The Fuck You Want To Public License, Version 2,
 * as published by Sam Hocevar. See the COPYING file for more details.
 */
#include "wsbench/client/dataset.hpp"

#include <chrono>
#include <fstream>
#include <stdexcept>

#include "json/json.hpp"

namespace th = wsbench::thrift;
namespace wpb = webservicebench;

std::vector<wsbench::client::Customer>
wsbench::client::loadDataSet(const std::filesystem::path& path) {
  std::ifstream input(path);
  if(!input) {
    throw std::runtime_error("Unable to open data set " + path.string());
  }
  // Indented file (whitespaces are refused by default)
  anch::json::MappingOptions options = anch::json::DEFAULT_MAPPING_OPTIONS;
  options.deserialize_max_discard_char = -1;
  std::vector<wsbench::client::Customer> customers;
  anch::json::deserialize(customers, input, options);
  return customers;
}

int64_t
wsbench::client::toMillis(const std::optional<anch::date::Date>& date) {
  if(!date) {
    return 0;
  }
  const std::chrono::sys_days days(*date);
  return std::chrono::duration_cast<std::chrono::milliseconds>(days.time_since_epoch()).count();
}

th::Customer
wsbench::client::toThrift(const wsbench::client::Customer& customer) {
  th::Customer cust;
  cust.__set_firstName(customer.firstName);
  cust.__set_lastName(customer.lastName);
  cust.__set_birthDate(wsbench::client::toMillis(customer.birthDate));
  if(customer.email) {
    cust.__set_email(*customer.email);
  }
  if(customer.address) {
    th::Address addr;
    addr.__set_lines(customer.address->lines);
    addr.__set_zipCode(customer.address->zipCode);
    addr.__set_city(customer.address->city);
    addr.__set_country(customer.address->country);
    cust.__set_address(std::move(addr));
  }
  std::vector<th::Phone> phones;
  phones.reserve(customer.phones.size());
  for(const wsbench::client::Phone& phone : customer.phones) {
    th::Phone& phon = phones.emplace_back();
    phon.__set_type(phone.type == wsbench::client::PhoneType::MOBILE ? th::PhoneType::MOBILE : th::PhoneType::LANDLINE);
    phon.__set_number(phone.number);
  }
  cust.__set_phones(std::move(phones));
  return cust;
}

wpb::Customer
wsbench::client::toProtobuf(const wsbench::client::Customer& customer) {
  wpb::Customer cust;
  cust.set_firstname(customer.firstName);
  cust.set_lastname(customer.lastName);
  cust.set_birthdate(wsbench::client::toMillis(customer.birthDate));
  if(customer.email) {
    cust.set_email(*customer.email);
  }
  if(customer.address) {
    wpb::Customer::Address* addr = cust.mutable_address();
    for(const std::string& line : customer.address->lines) {
      addr->add_lines(line);
    }
    addr->set_zipcode(customer.address->zipCode);
    addr->set_city(customer.address->city);
    addr->set_country(customer.address->country);
  }
  for(const wsbench::client::Phone& phone : customer.phones) {
    wpb::Customer::Phone* phon = cust.add_phones();
    phon->set_number(phone.number);
    phon->set_type(phone.type == wsbench::client::PhoneType::MOBILE ? wpb::Customer::Phone::MOBILE : wpb::Customer::Phone::LANDLINE);
  }
  return cust;
}

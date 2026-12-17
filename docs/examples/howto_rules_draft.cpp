// Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "peejay/rules/non_terminal_rule.hpp"

namespace {

using namespace std::string_view_literals;
using policies = peejay::default_policies;

// The values that are needed to make an address.
struct address_draft {
  std::string name;
  std::uint16_t port = 0;
};

// An address has no default constructor and can't be changed once it has been made.
class address {
public:
  explicit address(address_draft&& d) : name_{std::move(d.name)}, port_{d.port} {}
  [[nodiscard]] std::string const& name() const noexcept { return name_; }
  [[nodiscard]] std::uint16_t port() const noexcept { return port_; }

private:
  std::string name_;
  std::uint16_t port_;
};

// Parses one {"name": ..., "port": ...} object into a draft.
class address_draft_rule final : public peejay::rules::object_rule<policies, 2> {
public:
  using value_type = address_draft;

  explicit address_draft_rule(address_draft* const d) : object_rule{{u8"name"sv, &d->name}, {u8"port"sv, &d->port}} {}
  [[nodiscard]] char const* name() const noexcept override { return "address"; }
};

// Parses an array of addresses. Each address is made from a complete address_draft.
using addresses_rule =
    peejay::rules::homogeneous_array_rule<policies, std::vector<address>, address_draft_rule, 0, address_draft>;

void show(std::u8string_view const input) {
  std::vector<address> addresses;
  peejay::rules::context<policies, addresses_rule> ctx{&addresses};
  auto p = ctx.make_parser();
  p.input(input).eof();

  std::cout << (p.has_error() ? p.last_error().message() : "OK") << ':';
  for (address const& a : addresses) {
    std::cout << ' ' << a.name() << '=' << a.port();
  }
  std::cout << '\n';
}

}  // end anonymous namespace

int main() {
  show(u8R"([{"name": "http", "port": 80}, {"name": "ssh", "port": 22}])"sv);
  show(u8R"([{"name": "http", "port": 80}, {"name": "ssh"}])"sv);
}

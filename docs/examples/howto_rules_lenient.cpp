// Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
#include <iostream>
#include <string>
#include <string_view>

#include "peejay/rules/non_terminal_rule.hpp"

namespace {

using namespace std::string_view_literals;
using policies = peejay::default_policies;

struct person {
  std::string name;
};

struct package {
  std::string name;
  std::string version;
  // The defaults for the optional properties.
  person author{"(unknown)"};
  bool is_private = false;
};

// "name" is required. Any other keys, such as "email", are ignored.
class person_rule final : public peejay::rules::lenient_object_rule<policies, 1> {
public:
  using value_type = person;

  explicit person_rule(person* const p) : lenient_object_rule{{u8"name"sv, &p->name}} {}
  [[nodiscard]] char const* name() const noexcept override { return "person"; }
};

// "name" and "version" are required. "author" and "private" are optional. Any other keys, such as "dependencies", are
// ignored.
class package_rule final : public peejay::rules::lenient_object_rule<policies, 2, 2, person_rule> {
public:
  using value_type = package;

  explicit package_rule(package* const p)
      : lenient_object_rule{{{u8"name"sv, &p->name}, {u8"version"sv, &p->version}},
                            {{u8"author"sv, &p->author}, {u8"private"sv, &p->is_private}}} {}
  [[nodiscard]] char const* name() const noexcept override { return "package"; }
};

void show(std::u8string_view const input) {
  package pkg;
  peejay::rules::context<policies, package_rule> ctx{&pkg};
  auto p = ctx.make_parser();
  p.input(input).eof();
  if (p.has_error()) {
    std::cout << p.last_error().message() << '\n';
    return;
  }
  std::cout << pkg.name << ' ' << pkg.version << " by " << pkg.author.name << " private=" << std::boolalpha
            << pkg.is_private << '\n';
}

}  // end anonymous namespace

int main() {
  // Most of this document's properties are not used by package_rule.
  show(
      u8R"({"name": "widget", "version": "1.4.0", "description": "Makes widgets",)"
      u8R"("keywords": ["widget", "gadget"], "author": {"name": "Ada", "email": "ada@example.com"},)"
      u8R"("dependencies": {"left-pad": "^1.3.0", "sprocket": {"version": "2.0.1", "optional": true}}})"sv);
  show(u8R"({"name": "gadget", "version": "0.1.0", "private": true})"sv);
  show(u8R"({"name": "gizmo", "license": "MIT"})"sv);
  show(u8R"({"name": "doohickey", "version": 2})"sv);
}

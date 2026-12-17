#pragma once

#include "ast.hpp"
#include "parser.hpp"

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A set of named parsers that may refer to each other. Copies share their rules.
class Collection
{
  public:
    // Adds a rule. Throws ast::GrammarError if the name is already taken.
    void Add(const std::string &name, const Parser &parser);

    // Returns the named rule. The returned parser keeps the collection's rules alive.
    // Throws std::out_of_range if there is no such rule.
    [[nodiscard]] auto Get(const std::string &name) const -> Parser;

    [[nodiscard]] auto Parse(const std::string &name, std::string_view source) const
        -> Result;

    [[nodiscard]] auto Contains(const std::string &name) const -> bool;

    // Rule names in the order they were added.
    [[nodiscard]] auto Names() const -> std::vector<std::string>;

  private:
    struct Storage
    {
        // std::map never moves its elements, so parsers may point at each other.
        std::map<std::string, Parser> rules;
        std::vector<std::string> order;
    };
    std::shared_ptr<Storage> storage = std::make_shared<Storage>();

    friend auto Generate(const ast::Grammar &grammar) -> Collection;
};

// Builds a parser for every rule of `grammar`. Each rule produces a NonTerminal named
// after it. Left recursion, direct or through other rules, produces left-nested trees:
// `Sum <- Sum '-' Num / Num` parses 1-2-3 as ((1 - 2) - 3). Throws ast::GrammarError for
// duplicate or undefined rules, and for left recursion where several cycles share no
// rule, which is not supported.
auto Generate(const ast::Grammar &grammar) -> Collection;

// Checks `grammar` as Generate does, without building parsers.
void Validate(const ast::Grammar &grammar);

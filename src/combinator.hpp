#pragma once

#include "parser.hpp"

#include <string>
#include <utility>
#include <vector>

namespace combinator
{

// Matches `value` exactly. Produces one Terminal.
auto Literal(const std::string &value) -> Parser;

// Matches one character between `start` and `end` inclusive (each one character long).
auto Range(const std::string &start, const std::string &end) -> Parser;

// Matches one character within any of the inclusive ranges. A single character `c` is
// the range {c, c}. An empty class never matches.
auto Class(const std::vector<std::pair<char, char>> &ranges) -> Parser;

// Matches every parser in order. An empty sequence matches the empty string.
auto Sequence(const std::vector<Parser> &parsers) -> Parser;

// Ordered choice: the first parser that matches wins.
auto Alternative(const std::vector<Parser> &parsers) -> Parser;

auto Optional(const Parser &parser) -> Parser;

// Repetition stops when the parser fails or matches without consuming input.
auto OneOrMore(const Parser &parser) -> Parser;

auto ZeroOrMore(const Parser &parser) -> Parser;

// Succeeds without consuming input if `parser` matches here.
auto And(const Parser &parser) -> Parser;

// Succeeds without consuming input if `parser` does not match here.
auto Not(const Parser &parser) -> Parser;

// Matches any single character.
auto Dot() -> Parser;

// How a rule's results are cached per input position.
enum class Memo
{
    // Cache every result. This packrat default keeps parsing linear in the input.
    Packrat,
    // Cache nothing. For the rules of a left-recursive cycle other than its leader:
    // their results change while the leader grows.
    None,
    // For the leader of a left-recursive cycle. The rule's recursive call first fails;
    // the rule is then parsed again, each time with its previous match as the answer to
    // the recursive call, until the match stops getting longer. This "seed growing"
    // turns `Sum <- Sum '-' Num / Num` into a left-nested tree.
    GrowSeed,
};

// Wraps the nodes `parser` produces in a NonTerminal named `type`.
auto Definition(const Parser &parser, const std::string &type, Memo memo = Memo::Packrat)
    -> Parser;

// Text for a character in error messages and grammar listings: printable characters
// as is, others as escapes (\n, \t, \033, ...).
auto EscapeChar(char c) -> std::string;

}; // namespace combinator

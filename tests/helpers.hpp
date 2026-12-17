#pragma once

#include "parser.hpp"

auto UnwrapSuccess(const Result &result) -> Success;

auto UnwrapFailure(const Result &result) -> Failure;

auto UnwrapTerminal(const Node &node) -> Terminal;

auto UnwrapNonTerminal(const Node &node) -> NonTerminal;

// One-line form of a tree: (Sum (Num "1") "-" (Num "2")).
auto Compact(const Node &node) -> std::string;

#pragma once

#include "ast.hpp"

#include <string_view>

// The grammar of PEG grammars (Ford, 2004), built by hand. ParseGrammar uses it to
// read grammar text.
auto GetPegGrammarAST() -> ast::Grammar;

// Reads a grammar written in PEG syntax, for example:
//
//     Sum    <- Number ('+' Number)*
//     Number <- [0-9]+
//
// Throws ast::GrammarError, with a line and column, if the text is not a valid grammar.
auto ParseGrammar(std::string_view text) -> ast::Grammar;

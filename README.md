# pegpp

A [parsing expression grammar](https://bford.info/pub/lang/peg.pdf) (PEG) parser
generator written in C++20. Give it a grammar, as text or as a C++ AST, and it builds a
parser that turns input into a concrete syntax tree.

- Every PEG operator: sequence, ordered choice `/`, `?`, `*`, `+`, `&`, `!`, `.`,
  literals, character classes and grouping.
- Packrat memoization, so a parse runs in time linear in the input.
- Parse errors name the line, column and what was expected there.
- Grammars are checked before use: undefined rules, duplicate rules and left recursion
  are reported instead of crashing at parse time.

## Getting started

Clone the repository and build:

```sh
git clone git@github.com:evansmal/pegpp.git
cd pegpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j12
```

This builds the `pegpp` library, the `parser` command and the tests. Building the tests
fetches [Catch2](https://github.com/catchorg/Catch2/); pass `-DBUILD_TESTING=OFF` to
skip them.

Run the tests:

```sh
ctest --test-dir build/tests
```

## Command line

```sh
build/parser examples/arithmetic.peg examples/arithmetic.txt
echo '[1, {"a": true}]' | build/parser examples/json.peg
build/parser examples/json.peg --print-grammar
```

`parser GRAMMAR [INPUT] [--start RULE] [--print-grammar]` parses INPUT (standard input
when it is missing or `-`) from the first rule of GRAMMAR, or from `--start RULE`, and
prints the parse tree. It exits with 0 when the whole input matches, 1 when it does not,
and 2 for any other error, such as an invalid grammar:

```
$ printf '(1 + 2) *' | build/parser examples/arithmetic.peg
-:line 1, column 10: expected [ \t\n], [0-9] or '(' but found end of input
```

## Library

```cpp
#include "generator.hpp"
#include "grammar.hpp"

const Collection parser = Generate(ParseGrammar(R"(
    Sum    <- Number ('+' Number)* !.
    Number <- [0-9]+
)"));

const Result result = parser.Parse("Sum", "1+23");
if (const auto *success = std::get_if<Success>(&result))
{
    Dump(success->node[0]); // Prints the tree: (Sum (Number "1") "+" (Number "2" "3"))
}
else
{
    std::cerr << std::get<Failure>(result).message << "\n";
}
```

- `ParseGrammar(text)` reads PEG syntax into an `ast::Grammar`. `ast::ToString` prints
  an `ast::Grammar` back as PEG syntax.
- `Generate(grammar)` validates the grammar and returns a `Collection` with one parser per
  rule. Both throw `ast::GrammarError` for an invalid grammar.
- `Collection::Parse(rule, input)` returns a `Success` with the parse tree and the
  unconsumed input, or a `Failure` with a message, offset, line, column and the list of
  expected terminals. End a rule with `!.` to require the whole input to match.
- Each rule produces a `NonTerminal` named after it, whose children are the
  `NonTerminal`s of the rules it matched and a `Terminal` for each literal, class or `.`
  match.
- Grammars can also be built in C++ from the `ast` types (see `GetPegGrammarAST()` in
  `src/grammar.cpp`), or parsers composed directly from the functions in
  `src/combinator.hpp`.

## Grammar syntax

The syntax is Ford's original PEG notation:

| Syntax              | Meaning                                               |
| ------------------- | ----------------------------------------------------- |
| `Name <- e`         | Defines a rule                                        |
| `'abc'` or `"abc"`  | Literal text                                          |
| `[a-z_]`            | One character from a class of ranges and characters   |
| `.`                 | Any one character                                     |
| `e1 e2`             | Sequence                                              |
| `e1 / e2`           | Ordered choice: `e2` is tried only if `e1` fails      |
| `e?` `e*` `e+`      | Optional, zero or more, one or more (greedy)          |
| `&e` `!e`           | Succeeds if `e` does, or does not, match; consumes nothing |
| `(e)`               | Grouping                                              |
| `# ...`             | Comment to the end of the line                        |

Literals and classes accept the escapes `\n \r \t \' \" \[ \] \\ \-` and octal escapes
from `\0` to `\377`. `examples/peg.peg` is the grammar of this syntax, written in itself.

PEG has no left recursion: write `Sum <- Sum '+' Number / Number` as
`Sum <- Number ('+' Number)*`.

## References

- [Parsing Expression Grammars: A Recognition-Based Syntactic Foundation](https://bford.info/pub/lang/peg.pdf)
- [Understanding Parser Combinators](https://fsharpforfunandprofit.com/posts/understanding-parser-combinators-2/)

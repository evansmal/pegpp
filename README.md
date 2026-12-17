# pegpp

[![Build](https://github.com/evansmal/pegpp/actions/workflows/build.yml/badge.svg)](https://github.com/evansmal/pegpp/actions/workflows/build.yml)

A PEG parser generator written in C++20.

pegpp reads a [parsing expression grammar](https://bford.info/pub/lang/peg.pdf) at
runtime and turns input into a parse tree. There is no code generation step, and the
library depends on nothing beyond the C++ standard library.

```
# sum.peg
Sum    <- Number ('+' Number)* !.
Number <- [0-9]+
```

```
$ echo -n '1+23' | parser sum.peg
(Sum
  (Number
    "1"
  )
  "+"
  (Number
    "2"
    "3"
  )
)

$ echo -n '1+' | parser sum.peg
-:line 1, column 3: expected [0-9] but found end of input
```

## Why pegpp

- **Grammars are data.** Load a `.peg` file at runtime, or build a grammar in C++.
- **Errors you can act on.** A failed parse reports the line, the column and what was
  expected there.
- **Left recursion.** Write `Sum <- Sum '-' Num / Num` and `1-2-3` parses as
  `(1-2)-3`, directly or through other rules.
- **Linear time.** Packrat memoization keeps backtracking from going exponential.
- **Checked before you parse.** Undefined and duplicate rules are reported up front,
  not as a crash halfway through an input.
- **Self-hosting.** [PEG's own grammar](examples/peg.peg), written in PEG, parses
  itself.

## Quick start

```sh
git clone git@github.com:evansmal/pegpp.git
cd pegpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j12
ctest --test-dir build/tests
```

This builds the `pegpp` library, the `parser` command and the tests. Building the tests
fetches [Catch2](https://github.com/catchorg/Catch2/); pass `-DBUILD_TESTING=OFF` to
skip them.

```sh
build/parser examples/arithmetic.peg examples/arithmetic.txt
echo '[1, {"a": true}]' | build/parser examples/json.peg
build/parser examples/json.peg --print-grammar
```

`parser GRAMMAR [INPUT] [--start RULE] [--print-grammar]` parses INPUT (standard input
when it is missing or `-`) from the first rule of GRAMMAR, or from `--start RULE`, and
prints the parse tree. It exits with 0 when the whole input matches, 1 when it does not,
and 2 for any other error, such as an invalid grammar.

## Use it in your project

Add pegpp with CMake's `FetchContent` and link the `pegpp` target:

```cmake
include(FetchContent)
FetchContent_Declare(pegpp GIT_REPOSITORY https://github.com/evansmal/pegpp.git GIT_TAG main)
FetchContent_MakeAvailable(pegpp)

target_link_libraries(your_target PRIVATE pegpp)
```

`add_subdirectory(path/to/pegpp)` works too. As a subproject pegpp builds only the
library; set `PEGPP_BUILD_TOOLS=ON` to build the `parser` command as well.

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
    Dump(success->node[0]); // Prints the tree shown at the top of this page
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
from `\0` to `\377`.

## Examples

| Grammar | What it shows |
| ------- | ------------- |
| [`examples/arithmetic.peg`](examples/arithmetic.peg) | Operator precedence, parentheses and whitespace |
| [`examples/json.peg`](examples/json.peg) | A complete JSON grammar, with [a sample input](examples/sample.json) |
| [`examples/peg.peg`](examples/peg.peg) | The grammar of PEG grammars; `parser examples/peg.peg examples/peg.peg` parses it with itself |

## Status and limitations

The full PEG notation is supported and covered by tests. Current limitations:

- **Long left-recursive chains are slow.** Parsing time grows with the square of the
  chain's length: 16,000 operators take about 15 seconds with `Sum <- Sum '-' Num / Num`
  but 0.05 seconds with `Sum <- Num ('-' Num)*`. Use repetition where inputs can be
  long.
- **Some left recursion is rejected.** Rules that are left-recursive through each other
  need one rule that is on every cycle among them; other grammars are rejected with an
  error naming the rules.
- **No semantic actions.** Parsing always produces a parse tree; walk the tree to build
  your own values.
- **Recursive descent.** Very deeply nested input, such as many thousands of nested
  parentheses, can overflow the stack.

## References

- [Parsing Expression Grammars: A Recognition-Based Syntactic Foundation](https://bford.info/pub/lang/peg.pdf)
- [Understanding Parser Combinators](https://fsharpforfunandprofit.com/posts/understanding-parser-combinators-2/)

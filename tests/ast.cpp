#include <catch2/catch_test_macros.hpp>

#include "ast.hpp"

using namespace ast;

TEST_CASE("Expressions print as PEG syntax", "[ToString]")
{
    REQUIRE(ToString(Expression(Literal("a'b\\\n"))) == "'a\\'b\\\\\\n'");
    REQUIRE(ToString(Expression(Literal(std::string("\001\177", 2)))) == "'\\001\\177'");
    REQUIRE(ToString(Expression(Dot())) == ".");
    REQUIRE(ToString(Expression(Identifier("Rule"))) == "Rule");
    REQUIRE(ToString(Expression(Range("a", "z"))) == "[a-z]");
    REQUIRE(ToString(Expression(Class({Range("0", "9")}, {Literal("-"), Literal("]")}))) ==
            "[0-9\\-\\]]");
    REQUIRE(ToString(Expression(Sequence(Literal("a"), Identifier("B")))) == "'a' B");
    REQUIRE(ToString(Expression(Alternative(Literal("a"), Literal("b")))) == "'a' / 'b'");
}

TEST_CASE("Printing adds parentheses only where precedence needs them", "[ToString]")
{
    const Expression a = Identifier("a");
    const Expression b = Identifier("b");
    REQUIRE(ToString(Sequence(Alternative(a, b), a)) == "(a / b) a");
    REQUIRE(ToString(Alternative(Sequence(a, b), a)) == "a b / a");
    REQUIRE(ToString(ZeroOrMore(Sequence(a, b))) == "(a b)*");
    REQUIRE(ToString(ZeroOrMore(a)) == "a*");
    REQUIRE(ToString(Not(ZeroOrMore(a))) == "!a*");
    REQUIRE(ToString(ZeroOrMore(Not(a))) == "(!a)*");
    REQUIRE(ToString(Not(And(a))) == "!(&a)");
    REQUIRE(ToString(Optional(OneOrMore(a))) == "(a+)?");
    REQUIRE(ToString(Sequence(Sequence(a, b), a)) == "(a b) a");
    REQUIRE(ToString(Sequence(Alternative(a), b)) == "a b");
    REQUIRE(ToString(Sequence()) == "");
}

TEST_CASE("Grammars print one rule per line", "[ToString]")
{
    const Grammar grammar(Definition(Identifier("A"), Sequence(Identifier("B"), Dot())),
                          Definition(Identifier("B"), Literal("b")));
    REQUIRE(ToString(grammar) == "A <- B .\nB <- 'b'\n");
}

TEST_CASE("Copying AST nodes copies them", "[AST]")
{
    Sequence original(Literal("a"), Literal("b"));
    Sequence copy = original; // Must not wrap `original` in a new sequence.
    REQUIRE(copy.children.size() == 2);
    Grammar grammar(Definition(Identifier("A"), Literal("a")));
    Grammar grammar_copy = grammar;
    REQUIRE(grammar_copy.definitions.size() == 1);
}

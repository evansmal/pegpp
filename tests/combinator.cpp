#include <catch2/catch_test_macros.hpp>

#include "helpers.hpp"

#include "combinator.hpp"

using namespace combinator;

TEST_CASE("Literals are parsed", "[Literal]")
{
    SECTION("Handle single values")
    {
        {
            auto res = UnwrapSuccess(Literal("a")("a"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "a");
        }
        {
            auto res = UnwrapSuccess(Literal("0")("0123"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.size() == 3);
            REQUIRE(res.remainder == "123");
            REQUIRE(UnwrapTerminal(res.node[0]).value == "0");
        }
    }
    SECTION("Handle multiple values")
    {
        {
            auto res = UnwrapSuccess(Literal("ABC")("ABC"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "ABC");
        }
        {
            auto res = UnwrapSuccess(Literal("123")("123456"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.size() == 3);
            REQUIRE(res.remainder == "456");
            REQUIRE(UnwrapTerminal(res.node[0]).value == "123");
        }
    }
    SECTION("Expect failure")
    {
        REQUIRE_NOTHROW(UnwrapFailure(Literal("X")("Y")));
        REQUIRE_NOTHROW(UnwrapFailure(Literal("XY")("YX")));
        REQUIRE_NOTHROW(UnwrapFailure(Literal("A")("")));
    }
}

TEST_CASE("Ranges are parsed", "[Range]")
{
    SECTION("Handle range values")
    {
        {
            auto res = UnwrapSuccess(Range("0", "9")("0"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "0");
        }
        {
            auto res = UnwrapSuccess(Range("0", "9")("9"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "9");
        }
        {
            auto res = UnwrapSuccess(Range("a", "z")("f"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "f");
        }
        {
            auto res = UnwrapSuccess(Range("0", "9")("5678"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.size() == 3);
            REQUIRE(res.remainder == "678");
            REQUIRE(UnwrapTerminal(res.node[0]).value == "5");
        }
    }
    SECTION("Expect failure") { REQUIRE_NOTHROW(UnwrapFailure(Range("0", "1")("2"))); }
}

TEST_CASE("Dot is parsed", "[Dot]")
{
    SECTION("Handle single values")
    {
        {
            auto res = UnwrapSuccess(Dot()("a"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "a");
        }
    }
}

TEST_CASE("Sequence parsers", "[Sequence]")
{
    SECTION("Parse sequence of literals")
    {
        {
            auto res = UnwrapSuccess(
                Sequence({Literal("A"), Literal("B"), Literal("C")})("ABC"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 3);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "A");
            REQUIRE(UnwrapTerminal(res.node[1]).value == "B");
            REQUIRE(UnwrapTerminal(res.node[2]).value == "C");
        }
    }
    SECTION("Expect failure")
    {
        REQUIRE_NOTHROW(
            UnwrapFailure(Sequence({Literal("0"), Literal("1"), Literal("2")})("092")));
    }
}

TEST_CASE("Alternative parsers", "[Alternative]")
{
    SECTION("Parse alternative set of literals")
    {
        {
            auto res = UnwrapSuccess(
                Alternative({Literal("A"), Literal("B"), Literal("C")})("C"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "C");
        }
        {
            auto res = UnwrapSuccess(Alternative({Literal("2"), Literal("1")})("123"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.size() == 2);
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
        }
    }
    SECTION("Expect failure")
    {
        REQUIRE_NOTHROW(UnwrapFailure(Alternative({Literal("0")})("1")));
        REQUIRE_NOTHROW(
            UnwrapFailure(Alternative({Literal("0"), Literal("1"), Literal("2")})("3")));
    }
}

TEST_CASE("Optional parsers", "[Optional]")
{
    SECTION("Parse optionals")
    {
        {
            auto res = UnwrapSuccess(Optional(Literal("1"))("1"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
        }
        {
            auto res = UnwrapSuccess(Optional(Literal("A"))("C"));
            REQUIRE(res.node.empty());
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 1);
        }
    }
}

TEST_CASE("One or more parsers", "[OneOrMore]")
{
    SECTION("Parse one or more literals")
    {
        {
            auto res = UnwrapSuccess(OneOrMore(Literal("1"))("1"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
        }
        {
            auto res = UnwrapSuccess(OneOrMore(Literal("1"))("111"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 3);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
            REQUIRE(UnwrapTerminal(res.node[1]).value == "1");
            REQUIRE(UnwrapTerminal(res.node[2]).value == "1");
        }
    }
    SECTION("Fail to parse a single literal")
    {
        REQUIRE_NOTHROW(UnwrapFailure(OneOrMore(Literal("1"))("0")));
        REQUIRE_NOTHROW(UnwrapFailure(OneOrMore(Literal("1"))("321")));
    }
}

TEST_CASE("Zero or more parsers", "[ZeroOrMore]")
{
    SECTION("Parse zero or more literals")
    {
        {
            auto res = UnwrapSuccess(ZeroOrMore(Literal("1"))("1"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
        }
        {
            auto res = UnwrapSuccess(ZeroOrMore(Literal("1"))("111"));
            REQUIRE(!res.node.empty());
            REQUIRE(res.node.size() == 3);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapTerminal(res.node[0]).value == "1");
            REQUIRE(UnwrapTerminal(res.node[1]).value == "1");
            REQUIRE(UnwrapTerminal(res.node[2]).value == "1");
        }
        {
            auto res = UnwrapSuccess(ZeroOrMore(Literal("1"))("0"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 1);
        }
        {
            auto res = UnwrapSuccess(ZeroOrMore(Literal("A"))("98765"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 5);
        }
        {
            auto res = UnwrapSuccess(ZeroOrMore(Literal("Z"))("ABC"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 3);
        }
    }
}

TEST_CASE("And parser", "[And]")
{
    SECTION("Parse AND literals")
    {
        {
            auto res = UnwrapSuccess(And(Literal("1"))("1"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 1);
        }
    }
}

TEST_CASE("Not parser", "[Not]")
{
    SECTION("Parse NOT literals")
    {
        {
            auto res = UnwrapSuccess(Not(Literal("1"))("0"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 1);
        }
        {
            auto res = UnwrapSuccess(Not(Literal("1"))("ABC"));
            REQUIRE(res.node.empty());
            REQUIRE(res.remainder.size() == 3);
        }
    }
}

TEST_CASE("Definition parser", "[Definition]")
{
    SECTION("Parse definitions")
    {
        {
            auto res = UnwrapSuccess(Definition(Literal("0"), "Zero")("0"));
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapNonTerminal(res.node[0]).children.size() == 1);
            REQUIRE(UnwrapNonTerminal(res.node[0]).type == "Zero");
            REQUIRE(UnwrapTerminal(UnwrapNonTerminal(res.node[0]).children[0]).value ==
                    "0");
        }
        {
            auto res = UnwrapSuccess(Definition(ZeroOrMore(Dot()), "All")("123456789"));
            REQUIRE(res.node.size() == 1);
            REQUIRE(res.remainder.empty());
            REQUIRE(UnwrapNonTerminal(res.node[0]).children.size() == 9);
            REQUIRE(UnwrapNonTerminal(res.node[0]).type == "All");
            REQUIRE(UnwrapTerminal(UnwrapNonTerminal(res.node[0]).children[0]).value ==
                    "1");
        }
        {
            auto parser =
                Definition(Sequence({OneOrMore(Literal("0")), OneOrMore(Literal("1"))}),
                           "ZerosAndOnes");

            {
                auto res = UnwrapSuccess(parser("0000011111"));

                REQUIRE(res.remainder.empty());

                REQUIRE(res.node.size() == 1);
                const auto &root = UnwrapNonTerminal(res.node[0]);

                REQUIRE(root.children.size() == 10);
                REQUIRE(root.type == "ZerosAndOnes");
                for (const auto &child : root.children)
                {
                    REQUIRE_NOTHROW(UnwrapTerminal(child));
                }
            }

            REQUIRE_NOTHROW(UnwrapFailure(parser("111000")));
            REQUIRE_NOTHROW(UnwrapFailure(parser("0")));
            REQUIRE_NOTHROW(UnwrapFailure(parser("")));
        }
    }
}

TEST_CASE("Terminals do not read past the end of the input", "[Literal][Range][Dot]")
{
    REQUIRE_NOTHROW(UnwrapFailure(Literal("abc")("ab")));
    REQUIRE_NOTHROW(UnwrapFailure(Range("a", "z")("")));
    REQUIRE_NOTHROW(UnwrapFailure(Dot()("")));
    REQUIRE(UnwrapSuccess(Literal("")("x")).remainder == "x");
}

TEST_CASE("Ranges compare characters as unsigned bytes", "[Range]")
{
    REQUIRE(UnwrapSuccess(Range("a", "\377")("\303\251")).remainder == "\251");
    REQUIRE_NOTHROW(UnwrapFailure(Range("a", "\377")("A")));
    REQUIRE_THROWS(Range("ab", "c"));
}

TEST_CASE("Classes match one character from a set", "[Class]")
{
    const auto parser = Class({{'a', 'f'}, {'_', '_'}, {'0', '9'}});
    REQUIRE(UnwrapTerminal(UnwrapSuccess(parser("c!")).node[0]).value == "c");
    REQUIRE(UnwrapTerminal(UnwrapSuccess(parser("_")).node[0]).value == "_");
    REQUIRE(UnwrapTerminal(UnwrapSuccess(parser("7")).node[0]).value == "7");
    REQUIRE(UnwrapFailure(parser("g")).expected == std::vector<std::string>{"[a-f_0-9]"});
    REQUIRE_NOTHROW(UnwrapFailure(Class({})("a")));
}

TEST_CASE("An empty sequence matches the empty string", "[Sequence]")
{
    const auto res = UnwrapSuccess(Sequence({})("abc"));
    REQUIRE(res.node.empty());
    REQUIRE(res.remainder == "abc");
}

TEST_CASE("Repetition of a parser that matches nothing terminates", "[ZeroOrMore][OneOrMore]")
{
    REQUIRE(UnwrapSuccess(ZeroOrMore(Optional(Literal("a")))("aab")).remainder == "b");
    REQUIRE(UnwrapSuccess(OneOrMore(ZeroOrMore(Literal("a")))("b")).remainder == "b");
    REQUIRE(UnwrapSuccess(ZeroOrMore(Not(Literal("a")))("b")).remainder == "b");
}

TEST_CASE("Predicates look ahead without consuming", "[And][Not]")
{
    REQUIRE_NOTHROW(UnwrapFailure(And(Literal("1"))("0")));
    REQUIRE_NOTHROW(UnwrapFailure(Not(Literal("1"))("1")));
    const auto keyword = Sequence({Literal("if"), Not(Range("a", "z"))});
    REQUIRE(UnwrapSuccess(keyword("if(")).remainder == "(");
    REQUIRE_NOTHROW(UnwrapFailure(keyword("iffy")));
}

TEST_CASE("Failures report the furthest position and what was expected", "[Failure]")
{
    SECTION("Single terminal")
    {
        const auto failure = UnwrapFailure(Literal("abc")("abd"));
        REQUIRE(failure.position == 0);
        REQUIRE(failure.line == 1);
        REQUIRE(failure.column == 1);
        REQUIRE(failure.expected == std::vector<std::string>{"'abc'"});
        REQUIRE(failure.message == "line 1, column 1: expected 'abc' but found \"a\"");
    }
    SECTION("Furthest failure across alternatives and lines")
    {
        const auto parser = Alternative({
            Sequence({Literal("a\n"), Literal("b"), Literal("c")}),
            Sequence({Literal("a\n"), Literal("b"), Range("0", "9")}),
            Literal("x"),
        });
        const auto failure = UnwrapFailure(parser("a\nb?"));
        REQUIRE(failure.position == 3);
        REQUIRE(failure.line == 2);
        REQUIRE(failure.column == 2);
        REQUIRE(failure.expected == std::vector<std::string>{"'c'", "[0-9]"});
        REQUIRE(failure.message ==
                "line 2, column 2: expected 'c' or [0-9] but found \"?\"");
    }
    SECTION("End of input")
    {
        const auto failure = UnwrapFailure(Sequence({Literal("a"), Dot()})("a"));
        REQUIRE(failure.message ==
                "line 1, column 2: expected any character but found end of input");
    }
    SECTION("Failures inside predicates are not reported")
    {
        const auto parser = Sequence({Not(Literal("ab")), Literal("a"), Literal("c")});
        const auto failure = UnwrapFailure(parser("ax"));
        REQUIRE(failure.expected == std::vector<std::string>{"'c'"});
        REQUIRE(failure.position == 1);
    }
}

TEST_CASE("Definitions memoize, so backtracking grammars stay fast", "[Definition]")
{
    // A <- 'a' A 'x' / 'a' A 'y' / 'a' takes 2^n steps on n a's without memoization.
    Parser a;
    const Parser reference(
        [&a](Context &context, std::size_t position) { return a.Run(context, position); });
    a = Definition(Alternative({Sequence({Literal("a"), reference, Literal("x")}),
                                Sequence({Literal("a"), reference, Literal("y")}),
                                Literal("a")}),
                   "A");
    const std::string input(60, 'a');
    const auto res = UnwrapSuccess(a(input));
    REQUIRE(res.remainder == std::string(59, 'a'));
}

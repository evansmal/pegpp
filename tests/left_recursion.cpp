#include <catch2/catch_test_macros.hpp>

#include "helpers.hpp"

#include "generator.hpp"
#include "grammar.hpp"

namespace
{

// Parses `input` from the first rule of `grammar`; returns the tree and what was left.
auto Parse(const std::string &grammar, const std::string &input) -> std::string
{
    const auto ast = ParseGrammar(grammar);
    const auto collection = Generate(ast);
    const auto result = collection.Parse(ast.definitions.front().identifier.value, input);
    if (const auto *failure = std::get_if<Failure>(&result))
    {
        return "failure: " + failure->message;
    }
    const auto &success = std::get<Success>(result);
    std::string text;
    for (const auto &node : success.node)
    {
        text += Compact(node);
    }
    return success.remainder.empty() ? text : text + " rest: " + success.remainder;
}

auto ErrorOf(const std::string &grammar) -> std::string
{
    try
    {
        Generate(ParseGrammar(grammar));
    }
    catch (const ast::GrammarError &error)
    {
        return error.what();
    }
    return "no error";
}

} // namespace

TEST_CASE("Direct left recursion builds a left-nested tree", "[LeftRecursion]")
{
    const std::string grammar = "Sum <- Sum '-' Num / Num\n"
                                "Num <- [0-9]\n";
    REQUIRE(Parse(grammar, "1") == R"((Sum (Num "1")))");
    REQUIRE(Parse(grammar, "1-2-3") ==
            R"((Sum (Sum (Sum (Num "1")) "-" (Num "2")) "-" (Num "3")))");
    REQUIRE(Parse(grammar, "1-2-") ==
            R"((Sum (Sum (Num "1")) "-" (Num "2")) rest: -)");
    REQUIRE(Parse(grammar, "-") ==
            "failure: line 1, column 1: expected [0-9] but found \"-\"");
}

TEST_CASE("Left-recursive rules at different levels give precedence", "[LeftRecursion]")
{
    const std::string grammar = "Expr <- Expr '+' Term / Term\n"
                                "Term <- Term '*' Num / Num\n"
                                "Num  <- [0-9]\n";
    REQUIRE(Parse(grammar, "1+2*3+4") ==
            R"((Expr (Expr (Expr (Term (Num "1"))) "+" (Term (Term (Num "2")) "*" (Num "3"))))"
            R"( "+" (Term (Num "4"))))");
}

TEST_CASE("Indirect left recursion grows through the cycle", "[LeftRecursion]")
{
    // A and B call each other first; A, defined first, grows the seed.
    const std::string grammar = "A <- B 'y' / 'a'\n"
                                "B <- A 'x'\n";
    REQUIRE(Parse(grammar, "axyxy") ==
            R"((A (B (A (B (A "a") "x") "y") "x") "y"))");
    REQUIRE(Parse("Start <- B\n" + grammar, "axyx") ==
            R"((Start (B (A (B (A "a") "x") "y") "x")))");
}

TEST_CASE("A rule recursive on both sides groups to the right", "[LeftRecursion]")
{
    // The right operand grows its own seed first, as in other seed-growing parsers.
    REQUIRE(Parse("E <- E '+' E / N\nN <- [0-9]\n", "1+2+3") ==
            R"((E (E (N "1")) "+" (E (E (N "2")) "+" (E (N "3")))))");
}

TEST_CASE("Left recursion terminates on empty matches and predicates", "[LeftRecursion]")
{
    REQUIRE(Parse("A <- A 'a' / ''\n", "aaa") ==
            R"((A (A (A (A "") "a") "a") "a"))");
    REQUIRE(Parse("A <- A 'a' / ''\n", "b") == R"((A "") rest: b)");
    REQUIRE(Parse("A <- &A 'x' / 'y'\n", "y") == R"((A "y"))");
    REQUIRE(Parse("A <- &A 'x' / 'y'\n", "x") ==
            "failure: line 1, column 1: expected 'y' but found \"x\"");
    REQUIRE(Parse("A <- A\n", "a") ==
            "failure: line 1, column 1: unexpected \"a\"");
}

TEST_CASE("Left recursion is found through rules that can match nothing", "[LeftRecursion]")
{
    // A reaches itself through Opt, which may consume nothing.
    REQUIRE(Parse("A <- Opt A 'a' / 'b'\nOpt <- '-'?\n", "baa") ==
            R"((A (Opt) (A (Opt) (A "b") "a") "a"))");
}

TEST_CASE("Left recursion with no rule on every cycle is rejected", "[LeftRecursion]")
{
    // Cycles A-B, A-C and C-D: removing any one rule leaves a cycle.
    REQUIRE(ErrorOf("A <- B 'b' / C 'c' / 'a'\n"
                    "B <- A 'x'\n"
                    "C <- D 'd' / A 'e'\n"
                    "D <- C 'y'\n") ==
            "Left recursion through rules A, B, C, D is not supported: no one rule is on "
            "every cycle");
    // A and C are both on every cycle of this group, so it is supported.
    REQUIRE(ErrorOf("A <- B 'b' / C 'c' / 'a'\n"
                    "B <- C 'x'\n"
                    "C <- A 'y'\n") == "no error");
}

TEST_CASE("Long left-recursive chains parse quickly", "[LeftRecursion]")
{
    std::string input = "1";
    for (int i = 0; i < 2000; ++i)
    {
        input += "-1";
    }
    const auto collection = Generate(ParseGrammar("Sum <- Sum '-' Num / Num\nNum <- [0-9]\n"));
    const auto result = UnwrapSuccess(collection.Parse("Sum", input));
    REQUIRE(result.remainder.empty());
    REQUIRE(UnwrapNonTerminal(result.node.at(0)).children.size() == 3);
}

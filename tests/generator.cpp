#include <catch2/catch_test_macros.hpp>

#include "helpers.hpp"

#include "ast.hpp"
#include "generator.hpp"

TEST_CASE("Generate and use collection", "[Generate]")
{
    SECTION("Generate empty collection")
    {
        const auto ast = ast::Grammar();
        const auto collection = Generate(ast);
    }
    SECTION("Generate simple collection")
    {
        const auto ast =
            ast::Grammar(ast::Definition(ast::Identifier("Zero"), ast::Literal("0")),
                         ast::Definition(ast::Identifier("One"), ast::Literal("1")),
                         ast::Definition(ast::Identifier("ZeroThenOne"),
                                         ast::Sequence(ast::Identifier("Zero"),
                                                       ast::Identifier("One"))));
        const auto collection = Generate(ast);

        {
            const auto result = collection.Get("Zero")("0");
            REQUIRE(UnwrapSuccess(result).remainder.empty());
            REQUIRE(UnwrapSuccess(result).node.size() == 1);
        }
        {
            const auto result = collection.Get("One")("1");
            REQUIRE(UnwrapSuccess(result).remainder.empty());
            REQUIRE(UnwrapSuccess(result).node.size() == 1);
        }
        {
            const auto result = collection.Get("ZeroThenOne")("01");
            REQUIRE(UnwrapSuccess(result).remainder.empty());
            REQUIRE(UnwrapSuccess(result).node.size() == 1);

            const auto root = UnwrapNonTerminal(UnwrapSuccess(result).node[0]);
            REQUIRE(root.type == "ZeroThenOne");
            REQUIRE(root.children.size() == 2);
            REQUIRE(UnwrapNonTerminal(root.children[0]).type == "Zero");
            REQUIRE(UnwrapNonTerminal(root.children[1]).type == "One");
        }
    }
}

TEST_CASE("Generated parsers outlive the grammar and the collection", "[Generate]")
{
    Parser parser;
    {
        Collection copy;
        {
            const auto collection = Generate(
                ast::Grammar(ast::Definition(ast::Identifier("A"),
                                             ast::Sequence(ast::Identifier("B"),
                                                           ast::Identifier("B"))),
                             ast::Definition(ast::Identifier("B"), ast::Literal("b"))));
            copy = collection;
        }
        REQUIRE(UnwrapSuccess(copy.Parse("A", "bb")).remainder.empty());
        parser = copy.Get("A");
    }
    const auto root = UnwrapNonTerminal(UnwrapSuccess(parser("bbb")).node.at(0));
    REQUIRE(root.type == "A");
    REQUIRE(root.children.size() == 2);
}

TEST_CASE("Collections list and look up rules", "[Generate]")
{
    const auto collection =
        Generate(ast::Grammar(ast::Definition(ast::Identifier("Z"), ast::Literal("z")),
                              ast::Definition(ast::Identifier("A"), ast::Literal("a"))));
    REQUIRE(collection.Names() == std::vector<std::string>{"Z", "A"});
    REQUIRE(collection.Contains("A"));
    REQUIRE_FALSE(collection.Contains("B"));
    REQUIRE_THROWS_AS(collection.Get("B"), std::out_of_range);
}

TEST_CASE("Invalid grammars are rejected when generating", "[Generate]")
{
    using namespace ast;
    const auto error_of = [](const Grammar &grammar) -> std::string
    {
        try
        {
            Generate(grammar);
        }
        catch (const GrammarError &error)
        {
            return error.what();
        }
        return "no error";
    };

    REQUIRE(error_of(Grammar(Definition(Identifier("A"), Literal("a")),
                             Definition(Identifier("A"), Literal("b")))) ==
            "Rule A is defined more than once");
    REQUIRE(error_of(Grammar(Definition(Identifier("A"), Optional(Identifier("B"))))) ==
            "Rule A refers to undefined rule B");
    REQUIRE(error_of(Grammar(Definition(Identifier("A"),
                                        Sequence(Identifier("A"), Literal("a"))))) ==
            "Left recursion is not supported: A -> A");
    REQUIRE(error_of(Grammar(Definition(Identifier("A"),
                                        Alternative(Identifier("B"), Literal("a"))),
                             Definition(Identifier("B"),
                                        Sequence(Identifier("C"), Identifier("A"))),
                             Definition(Identifier("C"), ZeroOrMore(Literal("c"))))) ==
            "Left recursion is not supported: A -> B -> A");
    REQUIRE(error_of(Grammar(Definition(Identifier("A"),
                                        Sequence(Literal("a"), Identifier("A"))))) ==
            "no error");
    REQUIRE(error_of(Grammar(Definition(Identifier("A"), Class({}, {Literal("ab")})))) ==
            "Expected a class member to be one character but found 'ab'");
}

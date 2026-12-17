#include <catch2/catch_test_macros.hpp>

#include "helpers.hpp"

#include "generator.hpp"
#include "grammar.hpp"

#include <fstream>
#include <iterator>

namespace
{

auto ReadExample(const std::string &name) -> std::string
{
    std::ifstream file(std::string(PEGPP_EXAMPLES_DIR) + "/" + name, std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

auto Normalize(std::string_view text) -> std::string
{
    return ast::ToString(ParseGrammar(text));
}

auto ErrorOf(std::string_view text) -> std::string
{
    try
    {
        ParseGrammar(text);
    }
    catch (const ast::GrammarError &error)
    {
        return error.what();
    }
    return "no error";
}

} // namespace

TEST_CASE("Grammar text is read into an AST", "[ParseGrammar]")
{
    REQUIRE(Normalize("A <- 'a' B* / !C .\nB<-[a-z_]\n  C <- (\"c\" / B)+ &A?") ==
            "A <- 'a' B* / !C .\nB <- [a-z_]\nC <- ('c' / B)+ &A?\n");
    REQUIRE(Normalize("# comment\nA <- # trailing\n  'x' # more\n") == "A <- 'x'\n");
    REQUIRE(Normalize("A <- \nB <- 'b' / ") == "A <- \nB <- 'b' / \n");
}

TEST_CASE("Escapes in literals and classes are resolved", "[ParseGrammar]")
{
    const auto grammar = ParseGrammar(R"(A <- '\n\t\r\'\"\\\[\]\-\101\60\0')");
    const auto &literal = std::get<ast::Literal>(grammar.definitions[0].expression);
    REQUIRE(literal.value == std::string("\n\t\r'\"\\[]-A0\0", 12));

    const auto collection = Generate(ParseGrammar(R"(A <- [\]\-a-c\\]+ !.)"));
    REQUIRE(UnwrapSuccess(collection.Parse("A", "]-ab\\c")).remainder.empty());
    REQUIRE_NOTHROW(UnwrapFailure(collection.Parse("A", "d")));

    const auto bytes = Generate(ParseGrammar(R"(A <- [\200-\377]+ !.)"));
    REQUIRE(UnwrapSuccess(bytes.Parse("A", "\303\251")).remainder.empty());
}

TEST_CASE("Invalid grammar text is reported with its position", "[ParseGrammar]")
{
    REQUIRE(ErrorOf("") ==
            "Syntax error in grammar at line 1, column 1: expected ' ', '\\t', "
            "'\\r\\n', '\\n', '\\r', '#' or [a-zA-Z_] but found end of input");
    REQUIRE(ErrorOf("A <- 'a'\nB <- )") ==
            "Syntax error in grammar at line 2, column 6: expected '&', '!', [a-zA-Z_], "
            "'(', ['], [\"], '[', '.' or '/' but found \")\"");
    REQUIRE(ErrorOf("A <- [z-a]") == "Range z-a has its start after its end");
}

TEST_CASE("Printing a grammar and reading it back gives the same grammar",
          "[ParseGrammar][ToString]")
{
    for (const auto *name : {"peg.peg", "json.peg", "arithmetic.peg"})
    {
        const std::string printed = Normalize(ReadExample(name));
        REQUIRE(Normalize(printed) == printed);
    }
    const std::string bootstrap = ast::ToString(GetPegGrammarAST());
    REQUIRE(Normalize(bootstrap) == bootstrap);
}

TEST_CASE("The PEG grammar written in PEG matches the built-in one", "[ParseGrammar]")
{
    const auto grammar = ParseGrammar(ReadExample("peg.peg"));
    REQUIRE(ast::ToString(grammar) == ast::ToString(GetPegGrammarAST()));

    // The parser generated from the text parses the text itself.
    const auto collection = Generate(grammar);
    const auto root = UnwrapNonTerminal(
        UnwrapSuccess(collection.Parse("Grammar", ReadExample("peg.peg"))).node.at(0));
    REQUIRE(root.type == "Grammar");
}

TEST_CASE("Grammars from text produce working parsers", "[ParseGrammar][Generate]")
{
    const auto json = Generate(ParseGrammar(ReadExample("json.peg")));
    REQUIRE(UnwrapSuccess(json.Parse("JSON", ReadExample("sample.json"))).remainder.empty());
    REQUIRE(UnwrapSuccess(json.Parse("JSON", R"( [1, -2.5e+3, "a\"b", {}] )"))
                .remainder.empty());
    REQUIRE(UnwrapFailure(json.Parse("JSON", "[1, 2,]")).message ==
            "line 1, column 7: expected [ \\t\\r\\n], '{', '[', '\"', '-', '0', [1-9], 'true', "
            "'false' or 'null' but found \"]\"");

    const auto arithmetic = Generate(ParseGrammar(ReadExample("arithmetic.peg")));
    const auto root = UnwrapNonTerminal(
        UnwrapSuccess(arithmetic.Parse("Expression", "1+2*3")).node.at(0));
    const auto sum = UnwrapNonTerminal(root.children.at(1));
    REQUIRE(sum.type == "Sum");
    // Sum <- Product (AddOp Product)*: "1", "+", "2*3".
    REQUIRE(sum.children.size() == 3);
    REQUIRE(UnwrapNonTerminal(sum.children[1]).type == "AddOp");
    REQUIRE(UnwrapNonTerminal(sum.children[2]).children.size() == 3);
}

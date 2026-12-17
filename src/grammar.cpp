#include "grammar.hpp"

#include "generator.hpp"

auto GetPegGrammarAST() -> ast::Grammar
{
    using namespace ast;
    return {
        Definition(Identifier("Grammar"),
                   Sequence(Identifier("Spacing"),
                            OneOrMore(Identifier("Definition")),
                            Identifier("EndOfFile"))),

        Definition(Identifier("Definition"),
                   Sequence(Identifier("Identifier"),
                            Identifier("LEFT_ARROW"),
                            Identifier("Expression"))),

        Definition(
            Identifier("Expression"),
            Sequence(Identifier("Sequence"),
                     ZeroOrMore(Sequence(Identifier("SLASH"), Identifier("Sequence"))))),

        Definition(Identifier("Sequence"), ZeroOrMore(Identifier("Prefix"))),

        Definition(Identifier("Prefix"),
                   Sequence(Optional(Alternative(Identifier("AND"), Identifier("NOT"))),
                            Identifier("Suffix"))),

        Definition(Identifier("Suffix"),
                   Sequence(Identifier("Primary"),
                            Optional(Alternative(Identifier("QUESTION"),
                                                 Identifier("STAR"),
                                                 Identifier("PLUS"))))),

        Definition(
            Identifier("Primary"),
            Alternative(Sequence(Identifier("Identifier"), Not(Identifier("LEFT_ARROW"))),
                        Sequence(Identifier("OPEN"),
                                 Identifier("Expression"),
                                 Identifier("CLOSE")),
                        Identifier("Literal"),
                        Identifier("Class"),
                        Identifier("DOT"))),

        Definition(Identifier("Identifier"),
                   Sequence(Identifier("IdentStart"),
                            ZeroOrMore(Identifier("IdentCont")),
                            Identifier("Spacing"))),

        Definition(Identifier("IdentStart"),
                   Class({Range("a", "z"), Range("A", "Z")}, {Literal("_")})),

        Definition(Identifier("IdentCont"),
                   Alternative(Identifier("IdentStart"), Class({Range("0", "9")}, {}))),

        Definition(
            Identifier("Literal"),
            Alternative(Sequence(Class({}, {Literal("'")}),
                                 ZeroOrMore(Sequence(Not(Class({}, {Literal("'")})),
                                                     Identifier("Char"))),
                                 Class({}, {Literal("'")}),
                                 Identifier("Spacing")),
                        Sequence(Class({}, {Literal("\"")}),
                                 ZeroOrMore(Sequence(Not(Class({}, {Literal("\"")})),
                                                     Identifier("Char"))),
                                 Class({}, {Literal("\"")}),
                                 Identifier("Spacing")))),

        Definition(Identifier("Class"),
                   Sequence(Literal("["),
                            ZeroOrMore(Sequence(Not(Literal("]")), Identifier("Range"))),
                            Literal("]"),
                            Identifier("Spacing"))),

        Definition(
            Identifier("Range"),
            Alternative(Sequence(Identifier("Char"), Literal("-"), Identifier("Char")),
                        Identifier("Char"))),

        Definition(Identifier("Char"),
                   Alternative(Sequence(Literal("\\"),
                                        Class({},
                                              {Literal("n"),
                                               Literal("r"),
                                               Literal("t"),
                                               Literal("'"),
                                               Literal("\""),
                                               Literal("["),
                                               Literal("]"),
                                               Literal("\\")})),
                               Sequence(Literal("\\"),
                                        Class({Range("0", "3")}, {}),
                                        Class({Range("0", "7")}, {}),
                                        Class({Range("0", "7")}, {})),
                               Sequence(Literal("\\"),
                                        Class({Range("0", "7")}, {}),
                                        Optional(Class({Range("0", "7")}, {}))),
                               Sequence(Literal("\\"), Literal("-")),
                               Sequence(Not(Literal("\\")), Dot()))),

        Definition(Identifier("LEFT_ARROW"),
                   Sequence(Literal("<-"), Identifier("Spacing"))),

        Definition(Identifier("SLASH"), Sequence(Literal("/"), Identifier("Spacing"))),

        Definition(Identifier("AND"), Sequence(Literal("&"), Identifier("Spacing"))),

        Definition(Identifier("NOT"), Sequence(Literal("!"), Identifier("Spacing"))),

        Definition(Identifier("QUESTION"), Sequence(Literal("?"), Identifier("Spacing"))),

        Definition(Identifier("STAR"), Sequence(Literal("*"), Identifier("Spacing"))),

        Definition(Identifier("PLUS"), Sequence(Literal("+"), Identifier("Spacing"))),

        Definition(Identifier("OPEN"), Sequence(Literal("("), Identifier("Spacing"))),

        Definition(Identifier("CLOSE"), Sequence(Literal(")"), Identifier("Spacing"))),

        Definition(Identifier("DOT"), Sequence(Literal("."), Identifier("Spacing"))),

        Definition(Identifier("Spacing"),
                   ZeroOrMore(Alternative(Identifier("Space"), Identifier("Comment")))),

        Definition(Identifier("Comment"),
                   Sequence(Literal("#"),
                            ZeroOrMore(Sequence(Not(Identifier("EndOfLine")), Dot())))),

        Definition(Identifier("Space"),
                   Alternative(Literal(" "), Literal("\t"), Identifier("EndOfLine"))),

        Definition(Identifier("EndOfLine"),
                   Alternative(Literal("\r\n"), Literal("\n"), Literal("\r"))),

        Definition(Identifier("EndOfFile"), Not(Dot()))};
}

namespace
{

auto Children(const NonTerminal &parent, const std::string &type)
    -> std::vector<const NonTerminal *>
{
    std::vector<const NonTerminal *> result;
    for (const auto &child : parent.children)
    {
        const auto *non_terminal = std::get_if<NonTerminal>(&child);
        if (non_terminal != nullptr && non_terminal->type == type)
        {
            result.push_back(non_terminal);
        }
    }
    return result;
}

auto Child(const NonTerminal &parent, const std::string &type) -> const NonTerminal *
{
    const auto found = Children(parent, type);
    return found.empty() ? nullptr : found.front();
}

// The source text a node matched, leaving out whitespace and comments.
auto Text(const Node &node) -> std::string
{
    if (const auto *terminal = std::get_if<Terminal>(&node))
    {
        return terminal->value;
    }
    const auto &non_terminal = std::get<NonTerminal>(node);
    if (non_terminal.type == "Spacing")
    {
        return "";
    }
    std::string result;
    for (const auto &child : non_terminal.children)
    {
        result += Text(child);
    }
    return result;
}

// The character a Char node stands for, with escapes resolved.
auto Unescape(const NonTerminal &character) -> char
{
    const std::string text = Text(character);
    if (text.size() == 1)
    {
        return text[0];
    }
    if (text[1] >= '0' && text[1] <= '7')
    {
        int value = 0;
        for (std::size_t i = 1; i < text.size(); ++i)
        {
            value = value * 8 + (text[i] - '0');
        }
        return static_cast<char>(value);
    }
    switch (text[1])
    {
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    default:
        return text[1];
    }
}

auto BuildExpression(const NonTerminal &expression) -> ast::Expression;

auto BuildPrimary(const NonTerminal &primary) -> ast::Expression
{
    if (const auto *identifier = Child(primary, "Identifier"))
    {
        return ast::Identifier(Text(*identifier));
    }
    if (const auto *expression = Child(primary, "Expression"))
    {
        return BuildExpression(*expression);
    }
    if (const auto *literal = Child(primary, "Literal"))
    {
        std::string value;
        for (const auto *character : Children(*literal, "Char"))
        {
            value += Unescape(*character);
        }
        return ast::Literal(value);
    }
    if (const auto *cls = Child(primary, "Class"))
    {
        std::vector<ast::Range> ranges;
        std::vector<ast::Literal> literals;
        for (const auto *range : Children(*cls, "Range"))
        {
            const auto bounds = Children(*range, "Char");
            if (bounds.size() == 2)
            {
                const char start = Unescape(*bounds[0]);
                const char end = Unescape(*bounds[1]);
                if (static_cast<unsigned char>(start) > static_cast<unsigned char>(end))
                {
                    throw ast::GrammarError("Range " + Text(*range) +
                                            " has its start after its end");
                }
                ranges.emplace_back(std::string(1, start), std::string(1, end));
            }
            else
            {
                literals.emplace_back(std::string(1, Unescape(*bounds[0])));
            }
        }
        return ast::Class(std::move(ranges), std::move(literals));
    }
    return ast::Dot();
}

auto BuildSuffix(const NonTerminal &suffix) -> ast::Expression
{
    ast::Expression primary = BuildPrimary(*Child(suffix, "Primary"));
    if (Child(suffix, "QUESTION") != nullptr)
    {
        return ast::Optional(std::move(primary));
    }
    if (Child(suffix, "STAR") != nullptr)
    {
        return ast::ZeroOrMore(std::move(primary));
    }
    if (Child(suffix, "PLUS") != nullptr)
    {
        return ast::OneOrMore(std::move(primary));
    }
    return primary;
}

auto BuildPrefix(const NonTerminal &prefix) -> ast::Expression
{
    ast::Expression suffix = BuildSuffix(*Child(prefix, "Suffix"));
    if (Child(prefix, "AND") != nullptr)
    {
        return ast::And(std::move(suffix));
    }
    if (Child(prefix, "NOT") != nullptr)
    {
        return ast::Not(std::move(suffix));
    }
    return suffix;
}

auto BuildSequence(const NonTerminal &sequence) -> ast::Expression
{
    std::vector<ast::Expression> prefixes;
    for (const auto *prefix : Children(sequence, "Prefix"))
    {
        prefixes.push_back(BuildPrefix(*prefix));
    }
    if (prefixes.size() == 1)
    {
        return std::move(prefixes.front());
    }
    return ast::Sequence(std::move(prefixes));
}

auto BuildExpression(const NonTerminal &expression) -> ast::Expression
{
    std::vector<ast::Expression> alternatives;
    for (const auto *sequence : Children(expression, "Sequence"))
    {
        alternatives.push_back(BuildSequence(*sequence));
    }
    if (alternatives.size() == 1)
    {
        return std::move(alternatives.front());
    }
    return ast::Alternative(std::move(alternatives));
}

} // namespace

auto ParseGrammar(std::string_view text) -> ast::Grammar
{
    static const Collection peg = Generate(GetPegGrammarAST());

    const Result result = peg.Parse("Grammar", text);
    if (const auto *failure = std::get_if<Failure>(&result))
    {
        throw ast::GrammarError("Syntax error in grammar at " + failure->message);
    }
    const auto &root = std::get<NonTerminal>(std::get<Success>(result).node.at(0));

    std::vector<ast::Definition> definitions;
    for (const auto *definition : Children(root, "Definition"))
    {
        definitions.emplace_back(ast::Identifier(Text(*Child(*definition, "Identifier"))),
                                 BuildExpression(*Child(*definition, "Expression")));
    }
    return ast::Grammar(std::move(definitions));
}

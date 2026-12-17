#include "ast.hpp"

#include "combinator.hpp"

#include <sstream>
#include <variant>

namespace ast
{

namespace
{

template <typename> inline constexpr bool AlwaysFalse = false;

// Binding strength of each form in PEG syntax, loosest first.
enum class Precedence
{
    Alternative,
    Sequence,
    Prefix,
    Suffix,
    Primary,
};

auto EscapeLiteral(const std::string &value) -> std::string
{
    std::string result = "'";
    for (const char c : value)
    {
        result += c == '\'' ? "\\'" : combinator::EscapeChar(c);
    }
    return result + "'";
}

auto EscapeClassChar(const std::string &value) -> std::string
{
    if (value.size() != 1)
    {
        throw GrammarError("Expected a single character in a class but found '" + value +
                           "'");
    }
    switch (value[0])
    {
    case ']':
        return "\\]";
    case '[':
        return "\\[";
    case '-':
        return "\\-";
    default:
        return combinator::EscapeChar(value[0]);
    }
}

auto ToString(const Range &range) -> std::string
{
    return EscapeClassChar(range.start) + "-" + EscapeClassChar(range.end);
}

auto ToString(const Class &cls) -> std::string
{
    std::string result = "[";
    for (const auto &range : cls.ranges)
    {
        result += ToString(range);
    }
    for (const auto &literal : cls.literals)
    {
        result += EscapeClassChar(literal.value);
    }
    return result + "]";
}

auto Print(const Expression &expression, Precedence context) -> std::string;

// A sequence or choice of exactly one element prints as that element.
auto SoleChild(const Expression &expression) -> const Expression *
{
    if (const auto *sequence = std::get_if<Box<Sequence>>(&expression))
    {
        return (*sequence)->children.size() == 1 ? &(*sequence)->children[0] : nullptr;
    }
    if (const auto *alternative = std::get_if<Box<Alternative>>(&expression))
    {
        return (*alternative)->children.size() == 1 ? &(*alternative)->children[0]
                                                    : nullptr;
    }
    return nullptr;
}

auto PrecedenceOf(const Expression &expression) -> Precedence
{
    return std::visit(
        [](const auto &node)
        {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, Box<Alternative>>)
            {
                return Precedence::Alternative;
            }
            else if constexpr (std::is_same_v<T, Box<Sequence>>)
            {
                return Precedence::Sequence;
            }
            else if constexpr (std::is_same_v<T, Box<And>> || std::is_same_v<T, Box<Not>>)
            {
                return Precedence::Prefix;
            }
            else if constexpr (std::is_same_v<T, Box<Optional>> ||
                               std::is_same_v<T, Box<ZeroOrMore>> ||
                               std::is_same_v<T, Box<OneOrMore>>)
            {
                return Precedence::Suffix;
            }
            else
            {
                return Precedence::Primary;
            }
        },
        expression);
}

auto Join(const std::vector<Expression> &children,
          const std::string &separator,
          Precedence context) -> std::string
{
    std::string result;
    for (std::size_t i = 0; i < children.size(); ++i)
    {
        if (i > 0)
        {
            result += separator;
        }
        result += Print(children[i], context);
    }
    return result;
}

// Prints `expression` so that it parses back as one unit where `context` is expected.
auto Print(const Expression &expression, Precedence context) -> std::string
{
    if (const auto *child = SoleChild(expression))
    {
        return Print(*child, context);
    }
    const std::string text = std::visit(
        [](const auto &node) -> std::string
        {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, Box<Alternative>>)
            {
                return Join(node->children, " / ", Precedence::Sequence);
            }
            else if constexpr (std::is_same_v<T, Box<Sequence>>)
            {
                return Join(node->children, " ", Precedence::Prefix);
            }
            else if constexpr (std::is_same_v<T, Box<And>>)
            {
                return "&" + Print(node->child, Precedence::Suffix);
            }
            else if constexpr (std::is_same_v<T, Box<Not>>)
            {
                return "!" + Print(node->child, Precedence::Suffix);
            }
            else if constexpr (std::is_same_v<T, Box<Optional>>)
            {
                return Print(node->child, Precedence::Primary) + "?";
            }
            else if constexpr (std::is_same_v<T, Box<ZeroOrMore>>)
            {
                return Print(node->child, Precedence::Primary) + "*";
            }
            else if constexpr (std::is_same_v<T, Box<OneOrMore>>)
            {
                return Print(node->child, Precedence::Primary) + "+";
            }
            else if constexpr (std::is_same_v<T, Class>)
            {
                return ToString(node);
            }
            else if constexpr (std::is_same_v<T, Range>)
            {
                return "[" + ToString(node) + "]";
            }
            else if constexpr (std::is_same_v<T, Literal>)
            {
                return EscapeLiteral(node.value);
            }
            else if constexpr (std::is_same_v<T, Dot>)
            {
                return ".";
            }
            else if constexpr (std::is_same_v<T, Identifier>)
            {
                return node.value;
            }
            else
            {
                static_assert(AlwaysFalse<T>, "Did not visit all possible cases");
            }
        },
        expression);
    if (PrecedenceOf(expression) < context)
    {
        return "(" + text + ")";
    }
    return text;
}

} // namespace

auto ToString(const Expression &expression) -> std::string
{
    return Print(expression, Precedence::Alternative);
}

auto ToString(const Definition &definition) -> std::string
{
    return definition.identifier.value + " <- " + ToString(definition.expression);
}

auto ToString(const Grammar &grammar) -> std::string
{
    std::string result;
    for (const auto &definition : grammar.definitions)
    {
        result += ToString(definition) + "\n";
    }
    return result;
}

} // namespace ast

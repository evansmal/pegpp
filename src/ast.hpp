#pragma once

#include "box.hpp"

#include <concepts>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace ast
{

// Thrown for a grammar that cannot be turned into a parser: a syntax error in grammar
// text, a duplicate or undefined rule, or left recursion.
class GrammarError : public std::runtime_error
{
  public:
    using std::runtime_error::runtime_error;
};

using Expression = std::variant<Box<struct Sequence>,
                                Box<struct Alternative>,
                                Box<struct Optional>,
                                Box<struct OneOrMore>,
                                Box<struct ZeroOrMore>,
                                Box<struct And>,
                                Box<struct Not>,
                                struct Class,
                                struct Dot,
                                struct Range,
                                struct Literal,
                                struct Identifier>;

// True unless the arguments are a single `Self`, so that a variadic constructor never
// takes over copying.
template <typename Self, typename... Args>
concept NotCopyOf =
    sizeof...(Args) != 1 || (!std::same_as<std::remove_cvref_t<Args>, Self> && ...);

// A reference to another rule.
struct Identifier
{
    Identifier(std::string value) : value{std::move(value)} {}
    std::string value;
};

struct Literal
{
    Literal(std::string value) : value{std::move(value)} {}
    std::string value;
};

// A character range; start and end are each one character.
struct Range
{
    Range(std::string start, std::string end)
        : start{std::move(start)}, end{std::move(end)}
    {
    }
    std::string start;
    std::string end;
};

// A character class: matches one character in any of the ranges or literals. Each
// literal is one character.
struct Class
{
    Class(std::vector<Range> ranges, std::vector<Literal> literals)
        : ranges{std::move(ranges)}, literals{std::move(literals)}
    {
    }
    std::vector<Range> ranges;
    std::vector<Literal> literals;
};

struct Dot
{
    Dot() = default;
};

struct Optional
{
    Optional(Expression child) : child{std::move(child)} {}
    Expression child;
};

struct ZeroOrMore
{
    ZeroOrMore(Expression child) : child{std::move(child)} {}
    Expression child;
};

struct OneOrMore
{
    OneOrMore(Expression child) : child{std::move(child)} {}
    Expression child;
};

struct And
{
    And(Expression child) : child{std::move(child)} {}
    Expression child;
};

struct Not
{
    Not(Expression child) : child{std::move(child)} {}
    Expression child;
};

struct Alternative
{
    template <typename... Children>
        requires NotCopyOf<Alternative, Children...>
    Alternative(Children &&...children)
        : children{Expression(std::forward<Children>(children))...}
    {
    }
    explicit Alternative(std::vector<Expression> children) : children{std::move(children)}
    {
    }
    std::vector<Expression> children;
};

struct Sequence
{
    template <typename... Children>
        requires NotCopyOf<Sequence, Children...>
    Sequence(Children &&...children)
        : children{Expression(std::forward<Children>(children))...}
    {
    }
    explicit Sequence(std::vector<Expression> children) : children{std::move(children)} {}
    std::vector<Expression> children;
};

struct Definition
{
    Definition(Identifier identifier, Expression expression)
        : identifier{std::move(identifier)}, expression{std::move(expression)}
    {
    }
    Identifier identifier;
    Expression expression;
};

// A list of rules. The first one is the start rule by convention.
struct Grammar
{
    template <typename... Definitions>
        requires NotCopyOf<Grammar, Definitions...> &&
                 (std::constructible_from<Definition, Definitions> && ...)
    Grammar(Definitions &&...definitions)
        : definitions{Definition(std::forward<Definitions>(definitions))...}
    {
    }
    explicit Grammar(std::vector<Definition> definitions)
        : definitions{std::move(definitions)}
    {
    }
    std::vector<Definition> definitions;
};

// Renders PEG syntax that ParseGrammar reads back to an equivalent grammar.
auto ToString(const Expression &expression) -> std::string;
auto ToString(const Definition &definition) -> std::string;
auto ToString(const Grammar &grammar) -> std::string;

} // namespace ast

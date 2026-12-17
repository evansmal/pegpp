#include "parser.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace
{

auto Escape(std::string_view value) -> std::string
{
    std::string result;
    for (const char c : value)
    {
        switch (c)
        {
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        case '"':
            result += "\\\"";
            break;
        case '\\':
            result += "\\\\";
            break;
        default:
            result += c;
        }
    }
    return result;
}

void Print(std::ostream &out, const Node &node, int level)
{
    const std::string indent(static_cast<std::size_t>(level) * 2, ' ');
    if (const auto *terminal = std::get_if<Terminal>(&node))
    {
        out << indent << "\"" << Escape(terminal->value) << "\"\n";
        return;
    }
    const auto &non_terminal = std::get<NonTerminal>(node);
    out << indent << "(" << non_terminal.type << "\n";
    for (const auto &child : non_terminal.children)
    {
        Print(out, child, level + 1);
    }
    out << indent << ")\n";
}

} // namespace

auto ToString(const Node &node, int level) -> std::string
{
    std::ostringstream out;
    Print(out, node, level);
    return out.str();
}

void Dump(const Node &node, int level) { std::cout << ToString(node, level); }

void Context::Expect(std::size_t position, const std::string &what)
{
    if (predicate_depth > 0 || position < furthest)
    {
        return;
    }
    if (position > furthest)
    {
        furthest = position;
        expected.clear();
    }
    if (std::find(expected.begin(), expected.end(), what) == expected.end())
    {
        expected.push_back(what);
    }
}

auto Context::MakeFailure() const -> Failure
{
    Failure failure;
    failure.position = furthest;
    failure.expected = expected;
    for (std::size_t i = 0; i < furthest && i < input.size(); ++i)
    {
        if (input[i] == '\n')
        {
            ++failure.line;
            failure.column = 1;
        }
        else
        {
            ++failure.column;
        }
    }

    std::ostringstream message;
    message << "line " << failure.line << ", column " << failure.column << ": ";
    if (!expected.empty())
    {
        message << "expected ";
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            if (i > 0)
            {
                message << (i + 1 == expected.size() ? " or " : ", ");
            }
            message << expected[i];
        }
        message << " but found ";
    }
    else
    {
        message << "unexpected ";
    }
    if (furthest < input.size())
    {
        message << "\"" << Escape(input.substr(furthest, 1)) << "\"";
    }
    else
    {
        message << "end of input";
    }
    failure.message = message.str();
    return failure;
}

auto Parser::operator()(std::string_view input) const -> Result
{
    Context context{input};
    auto match = Run(context, 0);
    if (match)
    {
        return Success{std::move(match->nodes), std::string(input.substr(match->end))};
    }
    return context.MakeFailure();
}

auto Parser::Run(Context &context, std::size_t position) const -> std::optional<Match>
{
    if (!function)
    {
        throw std::logic_error("Tried to run an empty parser");
    }
    return (*function)(context, position);
}

#include "combinator.hpp"

#include <atomic>
#include <stdexcept>

namespace combinator
{

auto EscapeChar(char c) -> std::string
{
    switch (c)
    {
    case '\n':
        return "\\n";
    case '\r':
        return "\\r";
    case '\t':
        return "\\t";
    case '\\':
        return "\\\\";
    default:
        break;
    }
    const auto byte = static_cast<unsigned char>(c);
    if (byte < 0x20 || byte == 0x7f)
    {
        std::string octal = "\\";
        octal += static_cast<char>('0' + ((byte >> 6) & 7));
        octal += static_cast<char>('0' + ((byte >> 3) & 7));
        octal += static_cast<char>('0' + (byte & 7));
        return octal;
    }
    return std::string(1, c);
}

namespace
{

auto DescribeLiteral(const std::string &value) -> std::string
{
    std::string result = "'";
    for (const char c : value)
    {
        result += c == '\'' ? "\\'" : EscapeChar(c);
    }
    return result + "'";
}

auto DescribeClassChar(char c) -> std::string
{
    switch (c)
    {
    case ']':
        return "\\]";
    case '[':
        return "\\[";
    case '-':
        return "\\-";
    default:
        return EscapeChar(c);
    }
}

void Append(std::vector<Node> &into, std::vector<Node> &&from)
{
    if (into.empty())
    {
        into = std::move(from);
        return;
    }
    for (auto &node : from)
    {
        into.push_back(std::move(node));
    }
}

} // namespace

auto Literal(const std::string &value) -> Parser
{
    const std::string description = DescribeLiteral(value);
    return Parser(
        [value, description](Context &context,
                             std::size_t position) -> std::optional<Match>
        {
            if (context.input.substr(position).starts_with(value))
            {
                return Match{{Terminal{value}}, position + value.size()};
            }
            context.Expect(position, description);
            return std::nullopt;
        });
}

auto Range(const std::string &start, const std::string &end) -> Parser
{
    if (start.size() != 1 || end.size() != 1)
    {
        throw std::invalid_argument("Expected range bounds to be length=1");
    }
    return Class({{start[0], end[0]}});
}

auto Class(const std::vector<std::pair<char, char>> &ranges) -> Parser
{
    std::string description = "[";
    for (const auto &[low, high] : ranges)
    {
        description += DescribeClassChar(low);
        if (low != high)
        {
            description += "-" + DescribeClassChar(high);
        }
    }
    description += "]";
    return Parser(
        [ranges, description](Context &context,
                              std::size_t position) -> std::optional<Match>
        {
            if (position < context.input.size())
            {
                const char c = context.input[position];
                const auto byte = static_cast<unsigned char>(c);
                for (const auto &[low, high] : ranges)
                {
                    if (byte >= static_cast<unsigned char>(low) &&
                        byte <= static_cast<unsigned char>(high))
                    {
                        return Match{{Terminal{std::string(1, c)}}, position + 1};
                    }
                }
            }
            context.Expect(position, description);
            return std::nullopt;
        });
}

auto Sequence(const std::vector<Parser> &parsers) -> Parser
{
    return Parser(
        [parsers](Context &context, std::size_t position) -> std::optional<Match>
        {
            Match result{{}, position};
            for (const auto &parser : parsers)
            {
                auto match = parser.Run(context, result.end);
                if (!match)
                {
                    return std::nullopt;
                }
                Append(result.nodes, std::move(match->nodes));
                result.end = match->end;
            }
            return result;
        });
}

auto Alternative(const std::vector<Parser> &parsers) -> Parser
{
    if (parsers.empty())
    {
        throw std::invalid_argument("Expected alternative to contain at least one parser");
    }
    return Parser(
        [parsers](Context &context, std::size_t position) -> std::optional<Match>
        {
            for (const auto &parser : parsers)
            {
                auto match = parser.Run(context, position);
                if (match)
                {
                    return match;
                }
            }
            return std::nullopt;
        });
}

auto Optional(const Parser &parser) -> Parser
{
    return Parser(
        [parser](Context &context, std::size_t position) -> std::optional<Match>
        {
            auto match = parser.Run(context, position);
            if (match)
            {
                return match;
            }
            return Match{{}, position};
        });
}

namespace
{

// Applies `parser` repeatedly from `result.end`, appending to `result`, until it fails
// or stops consuming input (which would otherwise loop forever).
void Repeat(const Parser &parser, Context &context, Match &result)
{
    while (true)
    {
        auto match = parser.Run(context, result.end);
        if (!match || match->end == result.end)
        {
            return;
        }
        Append(result.nodes, std::move(match->nodes));
        result.end = match->end;
    }
}

} // namespace

auto OneOrMore(const Parser &parser) -> Parser
{
    return Parser(
        [parser](Context &context, std::size_t position) -> std::optional<Match>
        {
            auto first = parser.Run(context, position);
            if (!first)
            {
                return std::nullopt;
            }
            Repeat(parser, context, *first);
            return first;
        });
}

auto ZeroOrMore(const Parser &parser) -> Parser
{
    return Parser(
        [parser](Context &context, std::size_t position) -> std::optional<Match>
        {
            Match result{{}, position};
            Repeat(parser, context, result);
            return result;
        });
}

auto And(const Parser &parser) -> Parser
{
    return Parser(
        [parser](Context &context, std::size_t position) -> std::optional<Match>
        {
            ++context.predicate_depth;
            const bool matched = parser.Run(context, position).has_value();
            --context.predicate_depth;
            if (matched)
            {
                return Match{{}, position};
            }
            return std::nullopt;
        });
}

auto Not(const Parser &parser) -> Parser
{
    return Parser(
        [parser](Context &context, std::size_t position) -> std::optional<Match>
        {
            ++context.predicate_depth;
            const bool matched = parser.Run(context, position).has_value();
            --context.predicate_depth;
            if (matched)
            {
                return std::nullopt;
            }
            return Match{{}, position};
        });
}

auto Dot() -> Parser
{
    return Parser(
        [](Context &context, std::size_t position) -> std::optional<Match>
        {
            if (position < context.input.size())
            {
                return Match{{Terminal{std::string(1, context.input[position])}},
                             position + 1};
            }
            context.Expect(position, "any character");
            return std::nullopt;
        });
}

auto Definition(const Parser &parser, const std::string &type, Memo memo) -> Parser
{
    static std::atomic<std::size_t> next_id{0};
    const std::size_t id = next_id++;
    const auto apply = [parser, type](Context &context,
                                      std::size_t position) -> std::optional<Match>
    {
        auto match = parser.Run(context, position);
        if (match)
        {
            match = Match{{NonTerminal{type, std::move(match->nodes)}}, match->end};
        }
        return match;
    };

    switch (memo)
    {
    case Memo::None:
        return Parser(apply);
    case Memo::Packrat:
        return Parser(
            [apply, id](Context &context, std::size_t position) -> std::optional<Match>
            {
                const auto key = std::make_pair(id, position);
                if (const auto found = context.memo.find(key);
                    found != context.memo.end())
                {
                    return found->second;
                }
                auto match = apply(context, position);
                context.memo.emplace(key, match);
                return match;
            });
    case Memo::GrowSeed:
        return Parser(
            [apply, id](Context &context, std::size_t position) -> std::optional<Match>
            {
                const auto key = std::make_pair(id, position);
                // A finished result, or the seed while this rule is growing here.
                if (const auto found = context.memo.find(key);
                    found != context.memo.end())
                {
                    return found->second;
                }
                context.memo[key] = std::nullopt;
                std::optional<std::size_t> best_end;
                while (true)
                {
                    auto match = apply(context, position);
                    if (!match || (best_end && match->end <= *best_end))
                    {
                        break;
                    }
                    best_end = match->end;
                    context.memo[key] = std::move(match);
                }
                return context.memo[key];
            });
    }
    throw std::invalid_argument("Unknown memo mode");
}

} // namespace combinator

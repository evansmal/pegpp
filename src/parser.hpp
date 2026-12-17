#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct Terminal;
struct NonTerminal;

// A node of the concrete syntax tree produced by a parser.
using Node = std::variant<Terminal, NonTerminal>;

struct Terminal
{
    std::string value;
};

struct NonTerminal
{
    std::string type;
    std::vector<Node> children;
};

// Renders a tree in the indented s-expression form used by Dump.
auto ToString(const Node &node, int level = 0) -> std::string;

// Writes ToString(node, level) to standard output.
void Dump(const Node &node, int level = 0);

// The outcome of running a parser over a whole input string.
struct Success
{
    std::vector<Node> node;
    std::string remainder;
};

struct Failure
{
    // Human readable: "line 1, column 3: expected 'a' or [0-9] but found 'x'".
    std::string message;
    // Offset of the furthest point the parser reached before failing.
    std::size_t position = 0;
    // 1-based line and column of position.
    std::size_t line = 1;
    std::size_t column = 1;
    // Descriptions of the terminals that would have let parsing continue there.
    std::vector<std::string> expected;
};

using Result = std::variant<Success, Failure>;

// What a parser produces when it matches: the nodes and the offset just past the match.
struct Match
{
    std::vector<Node> nodes;
    std::size_t end;
};

// State for one parse of one input: error tracking and the packrat memo table.
class Context
{
  public:
    explicit Context(std::string_view input) : input{input} {}

    // Records that the terminal described by `what` was expected at `position`.
    // Only the furthest position is kept. Ignored inside a predicate (& or !).
    void Expect(std::size_t position, const std::string &what);

    [[nodiscard]] auto MakeFailure() const -> Failure;

    std::string_view input;
    // Depth of nested predicates; failures inside them are not reported.
    int predicate_depth = 0;

    struct MemoKeyHash
    {
        auto operator()(const std::pair<std::size_t, std::size_t> &key) const
            -> std::size_t
        {
            return std::hash<std::size_t>{}(key.first) * 31 +
                   std::hash<std::size_t>{}(key.second);
        }
    };
    // (rule id, position) -> result of applying that rule there.
    std::unordered_map<std::pair<std::size_t, std::size_t>,
                       std::optional<Match>,
                       MemoKeyHash>
        memo;

  private:
    std::size_t furthest = 0;
    std::vector<std::string> expected;
};

class Parser
{
  public:
    using Function = std::function<std::optional<Match>(Context &, std::size_t)>;

    Parser() = default;
    explicit Parser(Function function)
        : function{std::make_shared<const Function>(std::move(function))}
    {
    }

    // Parses a prefix of `input`. The remainder of a success is what was not consumed.
    auto operator()(std::string_view input) const -> Result;

    // Runs the parser at `position` within the context's input. Used by combinators.
    auto Run(Context &context, std::size_t position) const -> std::optional<Match>;

    [[nodiscard]] explicit operator bool() const { return function != nullptr; }

  private:
    std::shared_ptr<const Function> function;
};

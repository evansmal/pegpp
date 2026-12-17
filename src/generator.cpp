#include "generator.hpp"

#include "box.hpp"
#include "combinator.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <stdexcept>

void Collection::Add(const std::string &name, const Parser &parser)
{
    if (storage->rules.contains(name))
    {
        throw ast::GrammarError("Tried to add parser " + name +
                                " to collection but it already exists");
    }
    storage->rules.emplace(name, parser);
    storage->order.push_back(name);
}

auto Collection::Get(const std::string &name) const -> Parser
{
    const auto found = storage->rules.find(name);
    if (found == storage->rules.end())
    {
        throw std::out_of_range("Tried to retrieve parser " + name +
                                " from collection but it doesn't exist");
    }
    const Parser *rule = &found->second;
    return Parser([rule, keep_alive = storage](Context &context, std::size_t position)
                  { return rule->Run(context, position); });
}

auto Collection::Parse(const std::string &name, std::string_view source) const -> Result
{
    return Get(name)(source);
}

auto Collection::Contains(const std::string &name) const -> bool
{
    return storage->rules.contains(name);
}

auto Collection::Names() const -> std::vector<std::string> { return storage->order; }

namespace
{

template <typename> inline constexpr bool AlwaysFalse = false;

auto SingleChar(const std::string &value, const std::string &what) -> char
{
    if (value.size() != 1)
    {
        throw ast::GrammarError("Expected " + what + " to be one character but found '" +
                                value + "'");
    }
    return value[0];
}

auto EmitExpression(const ast::Expression &expression,
                    const std::map<std::string, Parser> &rules) -> Parser
{
    return std::visit(
        [&rules](const auto &node) -> Parser
        {
            using T = std::decay_t<decltype(node)>;
            const auto emit_all = [&rules](const std::vector<ast::Expression> &children)
            {
                std::vector<Parser> parsers;
                parsers.reserve(children.size());
                for (const auto &child : children)
                {
                    parsers.push_back(EmitExpression(child, rules));
                }
                return parsers;
            };
            if constexpr (std::is_same_v<T, Box<ast::Sequence>>)
            {
                return combinator::Sequence(emit_all(node->children));
            }
            else if constexpr (std::is_same_v<T, Box<ast::Alternative>>)
            {
                if (node->children.empty())
                {
                    throw ast::GrammarError("Expected a choice to have an alternative");
                }
                return combinator::Alternative(emit_all(node->children));
            }
            else if constexpr (std::is_same_v<T, Box<ast::Optional>>)
            {
                return combinator::Optional(EmitExpression(node->child, rules));
            }
            else if constexpr (std::is_same_v<T, Box<ast::ZeroOrMore>>)
            {
                return combinator::ZeroOrMore(EmitExpression(node->child, rules));
            }
            else if constexpr (std::is_same_v<T, Box<ast::OneOrMore>>)
            {
                return combinator::OneOrMore(EmitExpression(node->child, rules));
            }
            else if constexpr (std::is_same_v<T, Box<ast::And>>)
            {
                return combinator::And(EmitExpression(node->child, rules));
            }
            else if constexpr (std::is_same_v<T, Box<ast::Not>>)
            {
                return combinator::Not(EmitExpression(node->child, rules));
            }
            else if constexpr (std::is_same_v<T, ast::Class>)
            {
                std::vector<std::pair<char, char>> ranges;
                for (const auto &range : node.ranges)
                {
                    ranges.emplace_back(SingleChar(range.start, "a range start"),
                                        SingleChar(range.end, "a range end"));
                }
                for (const auto &literal : node.literals)
                {
                    const char c = SingleChar(literal.value, "a class member");
                    ranges.emplace_back(c, c);
                }
                return combinator::Class(ranges);
            }
            else if constexpr (std::is_same_v<T, ast::Range>)
            {
                return combinator::Class({{SingleChar(node.start, "a range start"),
                                           SingleChar(node.end, "a range end")}});
            }
            else if constexpr (std::is_same_v<T, ast::Dot>)
            {
                return combinator::Dot();
            }
            else if constexpr (std::is_same_v<T, ast::Literal>)
            {
                return combinator::Literal(node.value);
            }
            else if constexpr (std::is_same_v<T, ast::Identifier>)
            {
                // The slot is filled in once every rule has been emitted.
                const Parser *rule = &rules.at(node.value);
                return Parser([rule](Context &context, std::size_t position)
                              { return rule->Run(context, position); });
            }
            else
            {
                static_assert(AlwaysFalse<T>, "Did not visit all possible cases");
            }
        },
        expression);
}

// Calls `visit` on every direct child expression of `expression`.
void ForEachChild(const ast::Expression &expression,
                  const std::function<void(const ast::Expression &)> &visit)
{
    std::visit(
        [&visit](const auto &node)
        {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, Box<ast::Sequence>> ||
                          std::is_same_v<T, Box<ast::Alternative>>)
            {
                for (const auto &child : node->children)
                {
                    visit(child);
                }
            }
            else if constexpr (std::is_same_v<T, Box<ast::Optional>> ||
                               std::is_same_v<T, Box<ast::ZeroOrMore>> ||
                               std::is_same_v<T, Box<ast::OneOrMore>> ||
                               std::is_same_v<T, Box<ast::And>> ||
                               std::is_same_v<T, Box<ast::Not>>)
            {
                visit(node->child);
            }
        },
        expression);
}

void CheckReferences(const std::string &rule,
                     const ast::Expression &expression,
                     const std::set<std::string> &defined)
{
    if (const auto *identifier = std::get_if<ast::Identifier>(&expression))
    {
        if (!defined.contains(identifier->value))
        {
            throw ast::GrammarError("Rule " + rule + " refers to undefined rule " +
                                    identifier->value);
        }
        return;
    }
    ForEachChild(expression,
                 [&](const ast::Expression &child)
                 { CheckReferences(rule, child, defined); });
}

// Whether `expression` can succeed without consuming input, given that answer for
// every rule.
auto Nullable(const ast::Expression &expression, const std::map<std::string, bool> &rules)
    -> bool
{
    return std::visit(
        [&rules](const auto &node) -> bool
        {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, Box<ast::Sequence>>)
            {
                for (const auto &child : node->children)
                {
                    if (!Nullable(child, rules))
                    {
                        return false;
                    }
                }
                return true;
            }
            else if constexpr (std::is_same_v<T, Box<ast::Alternative>>)
            {
                for (const auto &child : node->children)
                {
                    if (Nullable(child, rules))
                    {
                        return true;
                    }
                }
                return false;
            }
            else if constexpr (std::is_same_v<T, Box<ast::OneOrMore>>)
            {
                return Nullable(node->child, rules);
            }
            else if constexpr (std::is_same_v<T, Box<ast::Optional>> ||
                               std::is_same_v<T, Box<ast::ZeroOrMore>> ||
                               std::is_same_v<T, Box<ast::And>> ||
                               std::is_same_v<T, Box<ast::Not>>)
            {
                return true;
            }
            else if constexpr (std::is_same_v<T, ast::Literal>)
            {
                return node.value.empty();
            }
            else if constexpr (std::is_same_v<T, ast::Identifier>)
            {
                return rules.at(node.value);
            }
            else
            {
                return false;
            }
        },
        expression);
}

// Adds to `calls` every rule `expression` may invoke before consuming any input.
void LeftCalls(const ast::Expression &expression,
               const std::map<std::string, bool> &nullable,
               std::set<std::string> &calls)
{
    if (const auto *identifier = std::get_if<ast::Identifier>(&expression))
    {
        calls.insert(identifier->value);
        return;
    }
    if (const auto *sequence = std::get_if<Box<ast::Sequence>>(&expression))
    {
        for (const auto &child : (*sequence)->children)
        {
            LeftCalls(child, nullable, calls);
            if (!Nullable(child, nullable))
            {
                return;
            }
        }
        return;
    }
    ForEachChild(expression,
                 [&](const ast::Expression &child)
                 { LeftCalls(child, nullable, calls); });
}

using CallGraph = std::map<std::string, std::set<std::string>>;

// Whether the rules in `nodes`, following only calls between them, contain a cycle.
auto HasCycle(const std::vector<std::string> &nodes, const CallGraph &calls) -> bool
{
    const std::set<std::string> within(nodes.begin(), nodes.end());
    std::set<std::string> active;
    std::set<std::string> done;
    const std::function<bool(const std::string &)> visit = [&](const std::string &rule)
    {
        active.insert(rule);
        for (const auto &callee : calls.at(rule))
        {
            if (!within.contains(callee) || done.contains(callee))
            {
                continue;
            }
            if (active.contains(callee) || visit(callee))
            {
                return true;
            }
        }
        active.erase(rule);
        done.insert(rule);
        return false;
    };
    for (const auto &rule : nodes)
    {
        if (!done.contains(rule) && visit(rule))
        {
            return true;
        }
    }
    return false;
}

// Rules reachable from `rule` through one or more calls.
auto Reachable(const std::string &rule, const CallGraph &calls) -> std::set<std::string>
{
    std::set<std::string> seen;
    std::vector<std::string> pending(calls.at(rule).begin(), calls.at(rule).end());
    while (!pending.empty())
    {
        const std::string next = pending.back();
        pending.pop_back();
        if (seen.insert(next).second)
        {
            pending.insert(pending.end(), calls.at(next).begin(), calls.at(next).end());
        }
    }
    return seen;
}

// Decides how each rule is memoized. A rule that can call itself without consuming
// input is left-recursive. Each group of rules that are left-recursive through each
// other gets one leader that grows its match (Memo::GrowSeed); the leader must be on
// every cycle of the group, so that every recursive call is answered by its seed. The
// rest of the group is not memoized. Throws ast::GrammarError for a group with no rule
// on every cycle.
auto ClassifyRules(const ast::Grammar &grammar) -> std::map<std::string, combinator::Memo>
{
    std::map<std::string, bool> nullable;
    for (const auto &definition : grammar.definitions)
    {
        nullable[definition.identifier.value] = false;
    }
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const auto &definition : grammar.definitions)
        {
            bool &value = nullable[definition.identifier.value];
            if (!value && Nullable(definition.expression, nullable))
            {
                value = true;
                changed = true;
            }
        }
    }

    CallGraph calls;
    for (const auto &definition : grammar.definitions)
    {
        LeftCalls(definition.expression, nullable, calls[definition.identifier.value]);
    }
    std::map<std::string, std::set<std::string>> reachable;
    for (const auto &definition : grammar.definitions)
    {
        reachable[definition.identifier.value] =
            Reachable(definition.identifier.value, calls);
    }

    std::map<std::string, combinator::Memo> memo;
    for (const auto &definition : grammar.definitions)
    {
        const std::string &rule = definition.identifier.value;
        if (memo.contains(rule) || !reachable[rule].contains(rule))
        {
            continue;
        }
        // The rules that are left-recursive through each other, in definition order.
        std::vector<std::string> group;
        for (const auto &other : grammar.definitions)
        {
            const std::string &name = other.identifier.value;
            if (reachable[rule].contains(name) && reachable[name].contains(rule))
            {
                group.push_back(name);
            }
        }

        std::optional<std::string> leader;
        for (const auto &candidate : group)
        {
            std::vector<std::string> rest;
            std::copy_if(group.begin(),
                         group.end(),
                         std::back_inserter(rest),
                         [&](const std::string &name) { return name != candidate; });
            if (!HasCycle(rest, calls))
            {
                leader = candidate;
                break;
            }
        }
        if (!leader)
        {
            std::string names;
            for (const auto &name : group)
            {
                names += (names.empty() ? "" : ", ") + name;
            }
            throw ast::GrammarError("Left recursion through rules " + names +
                                    " is not supported: no one rule is on every cycle");
        }
        for (const auto &name : group)
        {
            memo[name] = name == *leader ? combinator::Memo::GrowSeed
                                         : combinator::Memo::None;
        }
    }
    return memo;
}

// Validate, returning how each left-recursive rule is memoized.
auto Check(const ast::Grammar &grammar) -> std::map<std::string, combinator::Memo>
{
    std::set<std::string> defined;
    for (const auto &definition : grammar.definitions)
    {
        if (!defined.insert(definition.identifier.value).second)
        {
            throw ast::GrammarError("Rule " + definition.identifier.value +
                                    " is defined more than once");
        }
    }
    for (const auto &definition : grammar.definitions)
    {
        CheckReferences(definition.identifier.value, definition.expression, defined);
    }
    return ClassifyRules(grammar);
}

} // namespace

void Validate(const ast::Grammar &grammar) { Check(grammar); }

auto Generate(const ast::Grammar &grammar) -> Collection
{
    const auto memo = Check(grammar);

    Collection collection;
    auto &rules = collection.storage->rules;
    for (const auto &definition : grammar.definitions)
    {
        collection.Add(definition.identifier.value, Parser());
    }
    for (const auto &definition : grammar.definitions)
    {
        const auto &name = definition.identifier.value;
        const auto found = memo.find(name);
        rules.at(name) = combinator::Definition(
            EmitExpression(definition.expression, rules),
            name,
            found == memo.end() ? combinator::Memo::Packrat : found->second);
    }
    return collection;
}

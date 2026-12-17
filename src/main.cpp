#include "ast.hpp"
#include "generator.hpp"
#include "grammar.hpp"
#include "parser.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace
{

constexpr const char *kUsage =
    "usage: parser GRAMMAR [INPUT] [--start RULE] [--print-grammar]\n"
    "\n"
    "Reads a PEG grammar from the file GRAMMAR, parses INPUT (a file, or standard\n"
    "input when INPUT is missing or -) and prints the parse tree.\n"
    "\n"
    "  --start RULE      rule to start from (default: the first rule)\n"
    "  --print-grammar   print the grammar as parsed instead of parsing input\n"
    "\n"
    "Exit status: 0 if the whole input matches, 1 if not, 2 for any other error.\n";

auto ReadAll(std::istream &stream) -> std::string
{
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

auto ReadFile(const std::string &path) -> std::string
{
    if (path == "-")
    {
        return ReadAll(std::cin);
    }
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("Could not open " + path);
    }
    return ReadAll(file);
}

struct Options
{
    std::string grammar_path;
    std::string input_path = "-";
    std::optional<std::string> start;
    bool print_grammar = false;
};

auto ParseOptions(const std::vector<std::string> &args) -> std::optional<Options>
{
    Options options;
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        if (args[i] == "--start" && i + 1 < args.size())
        {
            options.start = args[++i];
        }
        else if (args[i] == "--print-grammar")
        {
            options.print_grammar = true;
        }
        else if (args[i] == "-" || !args[i].starts_with("-"))
        {
            positional.push_back(args[i]);
        }
        else
        {
            return std::nullopt;
        }
    }
    if (positional.empty() || positional.size() > 2)
    {
        return std::nullopt;
    }
    options.grammar_path = positional[0];
    if (positional.size() == 2)
    {
        options.input_path = positional[1];
    }
    return options;
}

auto Run(const Options &options) -> int
{
    const ast::Grammar grammar = ParseGrammar(ReadFile(options.grammar_path));
    if (options.print_grammar)
    {
        std::cout << ast::ToString(grammar);
        return 0;
    }
    if (grammar.definitions.empty())
    {
        std::cerr << "error: the grammar has no rules\n";
        return 2;
    }
    const Collection collection = Generate(grammar);
    const std::string start =
        options.start.value_or(grammar.definitions.front().identifier.value);
    if (!collection.Contains(start))
    {
        std::cerr << "error: the grammar has no rule named " << start << "\n";
        return 2;
    }

    const std::string input = ReadFile(options.input_path);
    const Result result = collection.Parse(start, input);
    if (const auto *failure = std::get_if<Failure>(&result))
    {
        std::cerr << options.input_path << ":" << failure->message << "\n";
        return 1;
    }
    const auto &success = std::get<Success>(result);
    for (const auto &node : success.node)
    {
        Dump(node);
    }
    if (!success.remainder.empty())
    {
        // Report where parsing stopped, so the user can see what was left over.
        std::size_t line = 1;
        std::size_t column = 1;
        for (std::size_t i = 0; i < input.size() - success.remainder.size(); ++i)
        {
            line += input[i] == '\n' ? 1 : 0;
            column = input[i] == '\n' ? 1 : column + 1;
        }
        std::cerr << options.input_path << ":line " << line << ", column " << column
                  << ": rule " << start << " matched only part of the input\n";
        return 1;
    }
    return 0;
}

} // namespace

auto main(int argc, char **argv) -> int
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    const auto options = ParseOptions(args);
    if (!options)
    {
        std::cerr << kUsage;
        return 2;
    }
    try
    {
        return Run(*options);
    }
    catch (const std::exception &error)
    {
        std::cerr << "error: " << error.what() << "\n";
        return 2;
    }
}

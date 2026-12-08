#include "command_line.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace wolfen::game {

using engine::platform::WindowMode;
using engine::render::GraphicsApi;
using engine::render::graphicsApiNamed;
using engine::render::shortName;

namespace {

// What a start option does once it is read.
enum class Option : std::uint8_t { GraphicsApi, Fullscreen, Software, Help, Version };

// One start option: everything the reading and the usage need to know about it.
struct OptionRow {
    Option option;
    std::string_view name;
    // In the usage ("<name>"); empty for an option with no value.
    std::string_view valuePlaceholder;
    // In the error when the value is missing ("a graphics API name").
    std::string_view valueDescription;
    // In the usage.
    std::string_view helpLine;
};

// Every start option, in the order the usage lists them.
constexpr std::array<OptionRow, 5> options{{
    {.option = Option::GraphicsApi,
     .name = "--graphics-api",
     .valuePlaceholder = "<name>",
     .valueDescription = "a graphics API name",
     .helpLine = "Draw with this graphics API. Available on this computer:"},
    {.option = Option::Fullscreen,
     .name = "--fullscreen",
     .valuePlaceholder = "",
     .valueDescription = "",
     .helpLine = "Start in borderless fullscreen."},
    {.option = Option::Software,
     .name = "--software",
     .valuePlaceholder = "",
     .valueDescription = "",
     .helpLine = "Draw with the CPU instead of the graphics card."},
    {.option = Option::Help,
     .name = "--help",
     .valuePlaceholder = "",
     .valueDescription = "",
     .helpLine = "Show this help and exit."},
    {.option = Option::Version,
     .name = "--version",
     .valuePlaceholder = "",
     .valueDescription = "",
     .helpLine = "Show the version and exit."},
}};

constexpr bool takesValue(const OptionRow& row) {
    return !row.valuePlaceholder.empty();
}

// An option that takes a value names it both in the usage and in its error.
static_assert(std::ranges::all_of(options,
                                  [](const OptionRow& row) {
                                      return takesValue(row) == !row.valueDescription.empty();
                                  }),
              "an option's value is described both for the usage and for its error, or not at all");

// The usage's help lines start this many spaces after the longest option as shown.
constexpr std::size_t spacesBeforeHelpLine = 2;

// An option as the usage shows it: its name, then its value if it takes one.
std::string shownOption(const OptionRow& row) {
    return takesValue(row) ? std::string{row.name} + " " + std::string{row.valuePlaceholder}
                           : std::string{row.name};
}

// The first row of the table that `matches` accepts, or null. A plain loop returning a pointer, so
// the code does not depend on whether the library's array iterators are pointers.
template <typename Row, std::size_t rowCount, typename Matches>
constexpr const Row* firstRow(const std::array<Row, rowCount>& table, const Matches& matches) {
    for (const Row& row : table) {
        if (matches(row)) {
            return &row;
        }
    }
    return nullptr;
}

// The option's row. Used only for the constants below, which are worked out while compiling: an
// option with no row leaves nothing to follow, and the build fails there.
constexpr const OptionRow& rowOf(Option option) {
    return *firstRow(options, [option](const OptionRow& row) { return row.option == option; });
}

// The help option's row: it wins over everything, and the hint line after an error names it.
constexpr const OptionRow& helpRow = rowOf(Option::Help);
// The version option's row: it wins over everything but the help option.
constexpr const OptionRow& versionRow = rowOf(Option::Version);
// The software option's row: with it, the graphics API option is ignored.
constexpr const OptionRow& softwareRow = rowOf(Option::Software);

template <typename List>
bool contains(const List& list, const std::ranges::range_value_t<List>& item) {
    return std::ranges::find(list, item) != std::ranges::end(list);
}

// The available graphics APIs by short name, in GraphicsApi's order: "vulkan, opengl", or
// "(none)".
std::string availableGraphicsApiNames(std::span<const GraphicsApi> availableGraphicsApis) {
    std::vector<GraphicsApi> inOrder(availableGraphicsApis.begin(), availableGraphicsApis.end());
    std::ranges::sort(inOrder);
    std::string names;
    for (const GraphicsApi graphicsApi : inOrder) {
        names += names.empty() ? "" : ", ";
        names += shortName(graphicsApi);
    }
    return names.empty() ? "(none)" : names;
}

// The graphics API with this name, or why it cannot be chosen: Wolfen does not know the name, or
// this computer does not support it.
std::expected<GraphicsApi, std::string>
namedGraphicsApi(std::string_view name, std::span<const GraphicsApi> availableGraphicsApis) {
    const std::optional<GraphicsApi> graphicsApi = graphicsApiNamed(name);
    const std::string available =
        ". Available: " + availableGraphicsApiNames(availableGraphicsApis);
    if (!graphicsApi) {
        return std::unexpected{"Unknown graphics API '" + std::string{name} + "'" + available};
    }
    if (!contains(availableGraphicsApis, *graphicsApi)) {
        return std::unexpected{"Graphics API '" + std::string{name} +
                               "' is not available on this computer" + available};
    }
    return *graphicsApi;
}

// An option as the player typed it.
struct TypedOption {
    std::string_view word;
    // The option the word names, or null when Wolfen has no such option.
    const OptionRow* row;
    // The word after it, when the option takes a value and one follows.
    std::optional<std::string_view> value;
};

// The words as options, left to right. An option that takes a value takes the word after it,
// unless that word starts with '-': such a word is never a value, but an option of its own.
std::vector<TypedOption> typedOptions(std::span<const std::string_view> words) {
    std::vector<TypedOption> typed;
    for (auto word = words.begin(); word != words.end(); ++word) {
        const OptionRow* row = firstRow(
            options, [word](const OptionRow& candidate) { return candidate.name == *word; });
        const auto next = std::next(word);
        const bool valueFollows =
            row != nullptr && takesValue(*row) && next != words.end() && !next->starts_with('-');
        typed.push_back({.word = *word,
                         .row = row,
                         .value = valueFollows ? std::optional{*next} : std::nullopt});
        if (valueFollows) {
            word = next; // the value is not an option of its own
        }
    }
    return typed;
}

// Whether the typed option is this option (an unknown option is none).
bool isOption(const TypedOption& typed, Option option) {
    return typed.row != nullptr && typed.row->option == option;
}

// An option as typed that is right on its own: Wolfen has it, and it has its value if it takes one.
struct CheckedOption {
    Option option;
    // The word after it, for an option that takes a value; nothing is read here for one that
    // takes none.
    std::string_view value;
};

// The typed option once checked, or why it is wrong: Wolfen has no such option, it was already
// given (readOptions: the options read before it), or it misses its value.
std::expected<CheckedOption, std::string> checkedOption(const TypedOption& typed,
                                                        std::span<const Option> readOptions) {
    const std::string quotedWord = "'" + std::string{typed.word} + "'";
    if (typed.row == nullptr) {
        return std::unexpected{"Unknown option " + quotedWord};
    }
    if (contains(readOptions, typed.row->option)) {
        return std::unexpected{"Option " + quotedWord + " given twice"};
    }
    if (!takesValue(*typed.row)) {
        return CheckedOption{.option = typed.row->option, .value = {}};
    }
    if (!typed.value) {
        return std::unexpected{"Option " + quotedWord + " needs " +
                               std::string{typed.row->valueDescription}};
    }
    return CheckedOption{.option = typed.row->option, .value = *typed.value};
}

// The play options with a checked option added, or why its value is wrong.
std::expected<CommandLine::PlayOptions, std::string>
withOption(CommandLine::PlayOptions playOptions, const CheckedOption& checked,
           std::span<const GraphicsApi> availableGraphicsApis) {
    switch (checked.option) {
    case Option::GraphicsApi: {
        const std::expected<GraphicsApi, std::string> graphicsApi =
            namedGraphicsApi(checked.value, availableGraphicsApis);
        if (!graphicsApi) {
            return std::unexpected{graphicsApi.error()};
        }
        playOptions.graphicsApi = *graphicsApi;
        break;
    }
    case Option::Fullscreen:
        playOptions.windowMode = WindowMode::Fullscreen;
        break;
    case Option::Software:
    case Option::Help:
    case Option::Version:
        break; // read from the words before the options are
    }
    return playOptions;
}

// The options to play with, or why the first wrong option, reading left to right, is wrong. Only
// for words with no help and no version option. With the software option, the graphics API option
// is ignored completely, with its value if one follows: nothing about it is checked.
std::expected<CommandLine::PlayOptions, std::string>
readPlayOptions(std::span<const std::string_view> words,
                std::span<const GraphicsApi> availableGraphicsApis) {
    CommandLine::PlayOptions playOptions{.graphicsApi = std::nullopt,
                                         .windowMode = WindowMode::Windowed,
                                         .isSoftwareAsked = contains(words, softwareRow.name)};
    std::vector<Option> readOptions;
    for (const TypedOption& typed : typedOptions(words)) {
        if (playOptions.isSoftwareAsked && isOption(typed, Option::GraphicsApi)) {
            continue;
        }
        const std::expected<CheckedOption, std::string> checked = checkedOption(typed, readOptions);
        if (!checked) {
            return std::unexpected{checked.error()};
        }
        const std::expected<CommandLine::PlayOptions, std::string> withThisOption =
            withOption(playOptions, *checked, availableGraphicsApis);
        if (!withThisOption) {
            return std::unexpected{withThisOption.error()};
        }
        playOptions = *withThisOption;
        readOptions.push_back(checked->option);
    }
    return playOptions;
}

} // namespace

CommandLine::CommandLine(std::span<const GraphicsApi> availableGraphicsApis)
    : availableGraphicsApis_(availableGraphicsApis.begin(), availableGraphicsApis.end()) {}

std::expected<CommandLine::StartRequest, std::string>
CommandLine::read(std::span<const std::string_view> words) const {
    // Neither option can be another option's value, as both start with '-'.
    if (contains(words, helpRow.name)) {
        return ShowHelp{};
    }
    if (contains(words, versionRow.name)) {
        return ShowVersion{};
    }
    return readPlayOptions(words, availableGraphicsApis_);
}

std::string CommandLine::usage() const {
    const std::size_t helpColumn =
        std::ranges::max(options | std::views::transform([](const OptionRow& row) {
                             return shownOption(row).size();
                         })) +
        spacesBeforeHelpLine;

    std::string text = "Usage: wolfen [options]\n"
                       "\n"
                       "Options:\n";
    for (const OptionRow& row : options) {
        const std::string shownOptionText = shownOption(row);
        text += "  " + shownOptionText + std::string(helpColumn - shownOptionText.size(), ' ') +
                std::string{row.helpLine};
        if (row.option == Option::GraphicsApi) {
            text += " " + availableGraphicsApiNames(availableGraphicsApis_);
        }
        text += '\n';
    }
    return text;
}

std::string CommandLine::hint() {
    return "Run 'wolfen " + std::string{helpRow.name} + "' to see the available options.";
}

} // namespace wolfen::game

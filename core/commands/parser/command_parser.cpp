#include "command_parser.h"
#include "../command_target_pattern.h"
#include "../native_parser.h"
#include "../../util/native_json.h"
#include <algorithm>
#include <regex>
#include <ranges>
#include <string_view>

namespace server_commands {
namespace {

constexpr std::string_view argument_whitespace = " \t\r\n\f\v";

std::string trim(const std::string &text) {
    const auto begin = text.find_first_not_of(argument_whitespace);
    return begin == std::string::npos ? "" : text.substr(begin, text.find_last_not_of(argument_whitespace) - begin + 1);
}

bool trailing_text_type(unsigned type) {
    return type == 4 || type == 9 || type == 11;
}

class String {
   public:
    explicit String(const char *text) {
        native_string_construct(&value, text);
    }
    ~String() {
        native_string_release(&value);
    }
    String(const String &) = delete;
    String &operator=(const String &) = delete;
    NativeGstdString value{};
};

void set_string(void *json, const char *name, NativeGstdString &string) {
    NativeJsonValue value{};
    native_json_value_construct_string(&value, &string);
    native_json_value_assign(native_json_value_insert_cstring(json, name), &value);
    native_json_release(&value);
}

}  // namespace

std::string parameter_regex(const Definitions &definitions, const Parameter &parameter) {
    constexpr const char *floating = R"(([+-]?(?=(\d|\.))\d{0,9}(\.\d{1,5})?([eE][-+]?\d{0,9}(\.\d{1,5})?)?)?)";
    switch (parameter.type) {
        case 0:
            return floating;
        case 1:
            return R"(([+-]?\d{1,9}))";
        case 2:
            return R"regex(((?:"((?:\\"|.)*?)"|([a-zA-Z_](?:[^ ])*))))regex";
        case 3: {
            std::string pattern = "\"?(";
            const auto values = definitions.enums.find(parameter.enum_name);
            if (values != definitions.enums.end()) {
                bool first = true;
                for (const auto &value : std::views::reverse(values->second)) {
                    if (!first) {
                        pattern += R"(\b|)";
                    }
                    first = false;
                    if (value.size() == 1 && std::string_view{".^$*+?()[{\\|"}.contains(value[0])) {
                        pattern += '\\';
                    }
                    pattern += value;
                }
            }
            return pattern + R"regex(\b)"?)regex";
        }
        case 4:
        case 11:
            return "(.*)";
        case 5:
            return R"((((?:(?:~?[+-]?)?\d{1,9}|(?:~)))\s+((?:(?:~?[+-]?)?\d{1,9})|(?:~))\s+((?:(?:~?[+-]?)?\d{1,9})|(?:~))))";
        case 6:
            return command_target_pattern;
        case 7:
            return "(true|false)";
        case 8:
            return "~?" + std::string{floating};
        case 10:
            return R"([-+]?([0-9]*\.[0-9]+|[0-9]+)\s[-+]?([0-9]*\.[0-9]+|[0-9]+)\s[-+]?([0-9]*\.[0-9]+|[0-9]+))";
        default:
            return "";
    }
}

TestResult test_overload(const Definitions &definitions, const Overload &overload, const std::string &arguments) {
    TestResult result;
    result.overload = &overload;
    std::string tokens = overload.tokens;
    if (tokens.empty()) {
        for (unsigned index = 0; index < overload.input.size(); ++index) {
            if (index) {
                tokens += ' ';
            }
            tokens += '{' + std::to_string(index) + '}';
        }
    }
    if (trim(tokens).empty()) {
        result.status = 2;
        return result;
    }
    unsigned word_index = 0;
    std::size_t start = 0;
    std::size_t consumed = 0;
    bool complete = true;
    while (start < tokens.size()) {
        result.remaining = arguments.substr(consumed);
        if (trim(result.remaining).empty()) {
            break;
        }
        const auto end = tokens.find(' ', start);
        const std::string word = tokens.substr(start, end == std::string::npos ? end : end - start);
        if (!word.empty()) {
            const auto close = word.find('}');
            if (word[0] != '{' || close == std::string::npos) {
                return result;
            }
            unsigned index = 0;
            for (std::size_t digit = 1; digit < close; ++digit) {
                if (word[digit] < '0' || word[digit] > '9' || index >= overload.input.size()) {
                    return result;
                }
                index = index * 10 + static_cast<unsigned>(word[digit] - '0');
            }
            if (index >= overload.input.size()) {
                return result;
            }
            const auto &parameter = overload.input[index];
            const std::regex placeholder{"\\{" + std::to_string(word_index) + "\\}"};
            const std::string parameter_pattern = parameter_regex(definitions, parameter);
            const std::string expression = std::regex_replace(word, placeholder, parameter_pattern);
            std::smatch match;
            bool found = std::regex_search(result.remaining, match, std::regex{expression, std::regex::icase});
            if (!found && !std::regex_replace(word, placeholder, "").empty()) {
                found = std::regex_search(result.remaining, match, std::regex{parameter_pattern});
            }
            const auto length = found ? static_cast<std::size_t>(match.length()) : 0;
            const bool boundary = found && (length == result.remaining.size() ||
                                            argument_whitespace.contains(result.remaining[length]));
            if (!found || match.position() != 0 || !boundary) {
                complete = parameter.type == 3 || parameter.type == 5 || parameter.type == 6 || parameter.type == 7 ||
                           parameter.type == 8 || parameter.type == 10;
                break;
            }
            Extraction extraction;
            extraction.type = parameter.type;
            extraction.values.reserve(match.size());
            for (const auto &group : match) {
                extraction.values.push_back(group.str());
            }
            if (match.size() > 1) {
                extraction.match = match[1].str();
            }
            result.extractions.push_back(std::move(extraction));
            consumed += length;
            while (consumed < arguments.size() && argument_whitespace.contains(arguments[consumed])) {
                ++consumed;
            }
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
        ++word_index;
    }
    result.remaining = arguments.substr(consumed);
    if (result.extractions.size() >= overload.required && trim(result.remaining).empty()) {
        result.status = complete ? 2 : 1;
    } else if (result.extractions.size() == overload.input.size() && !trim(result.remaining).empty()) {
        result.status = 0;
    } else {
        result.status = result.extractions.empty() ? static_cast<unsigned>(complete) : 1;
    }
    return result;
}

std::vector<TestResult> scope_overloads(const Definitions &definitions, std::span<const Overload> overloads,
                                        const std::string &arguments) {
    std::vector<TestResult> tested;
    unsigned complete_count = 0;
    std::size_t longest_complete = 0;
    std::size_t longest_partial = 0;
    for (const auto &overload : overloads) {
        auto result = test_overload(definitions, overload, arguments);
        if (result.status == 2) {
            ++complete_count;
            longest_complete = std::max(longest_complete, result.extractions.size());
        }
        if (result.status) {
            longest_partial = std::max(longest_partial, result.extractions.size());
        }
        tested.push_back(std::move(result));
    }
    std::vector<TestResult> scoped;
    for (auto &result : tested) {
        if (result.status == 2 && result.extractions.size() == longest_complete) {
            if (!result.extractions.empty() && trailing_text_type(result.extractions.back().type)) {
                --longest_complete;
            }
            scoped.push_back(std::move(result));
        }
    }
    for (auto &result : tested) {
        if (result.status == 1 && result.extractions.size() >= (complete_count ? longest_complete : longest_partial)) {
            scoped.push_back(std::move(result));
        }
    }
    return scoped;
}

void extract_inputs(void *parser, const NativeCommand &command, const char *name, const TestResult &result,
                    void *json) {
    std::vector<std::unique_ptr<String>> strings;
    std::vector<NativeCommandExtraction> extractions(result.extractions.size());
    std::vector<std::vector<NativeGstdString>> captures(result.extractions.size());
    const auto keep = [&](const std::string &text) {
        auto value = std::make_unique<String>(text.c_str());
        const auto native = value->value;
        strings.push_back(std::move(value));
        return native;
    };
    for (unsigned index = 0; index < result.extractions.size(); ++index) {
        const auto &source = result.extractions[index];
        auto &values = captures[index];
        for (const auto &value : source.values) {
            values.push_back(keep(value));
        }
        extractions[index] = {
            {reinterpret_cast<u32>(values.data()), reinterpret_cast<u32>(values.data() + values.size()),
             reinterpret_cast<u32>(values.data() + values.size())},
            source.type,
            keep(source.match)};
    }
    NativeIntellisenseCommandOverload overload{};
    overload.version = command.reserved_04;
    overload.command_name = command.name;
    overload.overload_name = result.overload->native->name;
    overload.input = result.overload->native->input;
    struct NativeTestResult {
        u32 status;
        NativeVector extractions;
        const NativeIntellisenseCommandOverload *overload;
        NativeGstdString remaining;
    } test{result.status,
           {reinterpret_cast<u32>(extractions.data()), reinterpret_cast<u32>(extractions.data() + extractions.size()),
            reinterpret_cast<u32>(extractions.data() + extractions.size())},
           &overload,
           keep(result.remaining)};
    static_assert(sizeof(NativeTestResult) == 0x18);
    String input{"input"};
    reinterpret_cast<void (*)(void *, const NativeTestResult *, void *, const NativeGstdString *)>(
        SEAM_CommandParser_extractInputs)(parser, &test, json, &input.value);
    String requested_name{name};
    set_string(json, "name", requested_name.value);
    set_string(json, "overload", overload.overload_name);
    NativeJsonValue version{};
    native_json_value_construct_int(&version, command.reserved_04);
    native_json_value_assign(native_json_value_insert_cstring(json, "version"), &version);
    native_json_release(&version);
}

}  // namespace server_commands

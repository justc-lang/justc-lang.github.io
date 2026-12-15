/*

MIT License

Copyright (c) 2025-2026 JustStudio. <https://juststudio.is-a.dev/>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

*/

#include "justo.hpp"

#include <charconv>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>
#include <vector>

#include "../justo.hpp"

namespace JUSTO_Parser {
namespace {

const Value* getPropertyValue(const Value& object, const std::string& name) {
    if (object.type != DataType::JSON_OBJECT) {
        return nullptr;
    }

    const auto it = object.properties.find(name);
    return it == object.properties.end() ? nullptr : &it->second.value;
}

bool readStringProperty(
    const Value& object,
    const std::string& name,
    std::string& output
) {
    const Value* value = getPropertyValue(object, name);
    if (!value || value->type != DataType::STRING) {
        return false;
    }

    output = value->string_value;
    return true;
}

bool readSizeProperty(
    const Value& object,
    const std::string& name,
    size_t& output
) {
    const Value* value = getPropertyValue(object, name);
    if (!value || value->type != DataType::NUMBER) {
        return false;
    }

    const std::string number = value->toNumericString();
    if (number.empty() || number.front() == '-') {
        return false;
    }

    uint64_t parsed = 0;
    const char* first = number.data();
    const char* last = first + number.size();
    const auto result = std::from_chars(first, last, parsed);

    if (result.ec != std::errc{} || result.ptr != last ||
        parsed > static_cast<uint64_t>(std::numeric_limits<size_t>::max())) {
        return false;
    }

    output = static_cast<size_t>(parsed);
    return true;
}

}

bool parseJUSTOTokens(
    const char* tokensJUSTO,
    std::vector<ParserToken>& parserTokens,
    std::string& input
) {
    if (!tokensJUSTO) {
        return false;
    }

    try {
        JUSTO::JUSTOParser parser;
        const Value root = parser.parse(std::string(tokensJUSTO));

        if (root.type != DataType::JSON_OBJECT) {
            return false;
        }

        const Value* inputValue = getPropertyValue(root, "input");
        const Value* tokensValue = getPropertyValue(root, "tokens");

        if (!inputValue || inputValue->type != DataType::STRING ||
            !tokensValue || tokensValue->type != DataType::JSON_ARRAY) {
            return false;
        }

        std::vector<ParserToken> parsedTokens;
        parsedTokens.reserve(tokensValue->array_elements.size());

        for (const Value& tokenValue : tokensValue->array_elements) {
            if (tokenValue.type != DataType::JSON_OBJECT) {
                return false;
            }

            ParserToken token;
            if (!readStringProperty(tokenValue, "type", token.type) ||
                !readStringProperty(tokenValue, "value", token.value) ||
                !readSizeProperty(tokenValue, "start", token.start)) {
                return false;
            }

            parsedTokens.push_back(std::move(token));
        }

        input += inputValue->string_value;
        parserTokens.insert(
            parserTokens.end(),
            parsedTokens.begin(),
            parsedTokens.end()
        );

        return !parserTokens.empty();
    } catch (const std::exception&) {
        return false;
    } catch (...) {
        return false;
    }
}

}

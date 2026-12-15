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

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../parser.h"
#include "../utility.h"
#include "../version.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "json.hpp"
#endif

#include "../justo.hpp"

namespace {

Value makeJUSTOCompatibleValue(const Value& value) {
    switch (value.type) {
        case DataType::LINK:
        case DataType::PATH:
        case DataType::VARIABLE:
            return Value::createString(value.string_value);

        case DataType::JUSTC_OBJECT: {
            std::unordered_map<std::string, Value> properties;
            properties.reserve(value.properties.size());

            for (const auto& entry : value.properties) {
                properties.emplace(
                    entry.first,
                    makeJUSTOCompatibleValue(entry.second.value)
                );
            }

            return Value::createJsonObject(properties);
        }

        case DataType::JSON_OBJECT: {
            std::unordered_map<std::string, Value> properties;
            properties.reserve(value.properties.size());

            for (const auto& entry : value.properties) {
                properties.emplace(
                    entry.first,
                    makeJUSTOCompatibleValue(entry.second.value)
                );
            }

            return Value::createJsonObject(properties);
        }

        case DataType::JSON_ARRAY: {
            std::vector<Value> elements;
            elements.reserve(value.array_elements.size());

            for (const Value& element : value.array_elements) {
                elements.push_back(makeJUSTOCompatibleValue(element));
            }

            return Value::createJsonArray(elements);
        }

        default:
            return value;
    }
}

std::string serializeJUSTOValue(const Value& value) {
    return JUSTO::valueToJUSTO(makeJUSTOCompatibleValue(value));
}

Value makeTokenValue(const ParserToken& token) {
    std::unordered_map<std::string, Value> properties;

    properties.emplace("type", Value::createString(token.type));
    properties.emplace("value", Value::createString(token.value));
    properties.emplace("start", Value::createNumberWithType(static_cast<uint64_t>(token.start), NumericType::UINT64));

    return Value::createJsonObject(properties);
}

Value makeTokensArray(const std::vector<ParserToken>& tokens) {
    std::vector<Value> elements;
    elements.reserve(tokens.size());

    for (const ParserToken& token : tokens) {
        elements.push_back(makeTokenValue(token));
    }

    return Value::createJsonArray(elements);
}

bool parseCanonicalArrayIndex(const std::string& key, size_t& index) {
    if (key.empty()) {
        return false;
    }

    if (key.size() > 1 && key.front() == '0') {
        return false;
    }

    size_t parsed = 0;
    const char* first = key.data();
    const char* last = first + key.size();
    const auto result = std::from_chars(first, last, parsed);

    if (result.ec != std::errc{} || result.ptr != last) {
        return false;
    }

    index = parsed;
    return true;
}

Value makeParseResultValue(const ParseResult& result) {
    if (result.array) {
        std::map<size_t, const Value*> indexedValues;
        bool validArray = true;

        for (const auto& entry : result.returnValues) {
            size_t index = 0;
            if (!parseCanonicalArrayIndex(entry.first, index) ||
                !indexedValues.emplace(index, &entry.second).second) {
                validArray = false;
                break;
            }
        }

        if (validArray) {
            std::vector<Value> elements;
            elements.reserve(indexedValues.size());

            size_t expectedIndex = 0;
            for (const auto& entry : indexedValues) {
                if (entry.first != expectedIndex) {
                    validArray = false;
                    break;
                }

                elements.push_back(makeJUSTOCompatibleValue(*entry.second));
                ++expectedIndex;
            }

            if (validArray) {
                return Value::createJsonArray(elements);
            }
        }
    }

    std::unordered_map<std::string, Value> properties;
    properties.reserve(result.returnValues.size());

    for (const auto& entry : result.returnValues) {
        properties.emplace(
            entry.first,
            makeJUSTOCompatibleValue(entry.second)
        );
    }

    return Value::createJsonObject(properties);
}

}

std::string JUSTOSerializer::escapeJUSTOString(const std::string& str) {
    return JUSTO::encodeLengthPrefixed('s', '"', str);
}

std::string JUSTOSerializer::valueToJUSTO(const Value& value) {
    return serializeJUSTOValue(value);
}

std::string JUSTOSerializer::tokensToJUSTO(const std::vector<ParserToken>& tokens) {
    return serializeJUSTOValue(makeTokensArray(tokens));
}

std::string JUSTOSerializer::serialize(const ParseResult& result) {
    const std::string justo = serializeJUSTOValue(makeParseResultValue(result));

    #ifdef __EMSCRIPTEN__
        if (!result.error.empty()) {
            return "{\"error\":\"" + JsonSerializer::escapeJsonString(result.error) + "\"}";
        }

        std::stringstream json;
        json << "{";

        json << "\"type\":\"justo\",\"return\":\"" << JsonSerializer::escapeJsonString(justo) << "\",";
        json << "\"logs\":" << JsonSerializer::serialize(result.logs) << ",";

        // logfile object
        json << "\"logfile\":{";
        json << "\"file\":\"" << JsonSerializer::escapeJsonString(result.logFilePath) << "\",";
        json << "\"logs\":\"" << JsonSerializer::escapeJsonString(result.logFileContent) << "\"";
        json << "},";

        // import logs array
        json << "\"imported\":";
        json << JsonSerializer::serialize(result.importLogs);

        json << "}";
        return json.str();
    #else
        return justo;
    #endif
}

std::string JUSTOSerializer::serialize(const std::vector<ParserToken>& tokens, const std::string& input) {
    std::unordered_map<std::string, Value> properties;

    properties.emplace("version", Value::createString(JUSTC_VERSION));
    properties.emplace("input", Value::createString(input));
    properties.emplace("tokens", makeTokensArray(tokens));

    return serializeJUSTOValue(Value::createJsonObject(properties));
}

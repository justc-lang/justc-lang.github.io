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

#ifndef JUSTO_HPP
#define JUSTO_HPP

#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "parser.h"
#include "utility.h"
#include "numtypes.h"

namespace JUSTO {

class OParser {
public:
    OParser(const std::string& source) : input(source), pos(0), end(source.size()) {
        if (!UnicodeUtility::isValidUTF8(source)) throw std::runtime_error("Out of range. JUSTO supports only UTF-8.");
    }

    OParser(const std::string& source, size_t start, size_t length) : input(source), pos(start), end(start + length) {
        if (start > source.size() || length > source.size() - start) {
            throw std::runtime_error("JUSTO: input range is out of bounds");
        }
    }

    char peek(size_t offset = 0) const {
        return offset < remaining() ? input[pos + offset] : '\0';
    }

    char advance() {
        if (pos >= end) return '\0';
        return input[pos++];
    }

    size_t remaining() const {
        return end - pos;
    }

    size_t position() const {
        return pos;
    }

    const std::string& source() const {
        return input;
    }

    bool atEnd() const {
        return pos >= end;
    }

    void skipWhitespace() {
        while (!atEnd() &&
               std::isspace(static_cast<unsigned char>(input[pos]))) {
            ++pos;
        }
    }

    bool match(char expected) {
        skipWhitespace();
        if (peek() != expected) return false;
        ++pos;
        return true;
    }

    size_t readLength() {
        skipWhitespace();

        if (!std::isdigit(static_cast<unsigned char>(peek()))) {
            fail("expected a decimal length");
        }

        size_t length = 0;
        do {
            const unsigned digit = static_cast<unsigned>(advance() - '0');
            if (length > (std::numeric_limits<size_t>::max() - digit) / 10) {
                fail("length value overflows size_t");
            }
            length = length * 10 + digit;
        } while (std::isdigit(static_cast<unsigned char>(peek())));

        return length;
    }

    std::string_view readPayload(size_t length) {
        if (length > remaining()) {
            fail("declared payload exceeds the available input");
        }

        const char* data = input.data() + pos;
        pos += length;
        return std::string_view(data, length);
    }

    std::string readQuotedPayload(char quote, size_t length) {
        skipWhitespace();
        if (advance() != quote) fail("expected payload delimiter");

        const std::string_view payload = readPayload(length);

        if (advance() != quote) {
            fail("payload closing delimiter does not match its declared length");
        }

        return std::string(payload);
    }

    std::string readIdentifier() {
        skipWhitespace();

        if (peek() == 's') {
            ++pos;
            const size_t length = readLength();
            return readQuotedPayload('"', length);
        }

        const size_t start = pos;
        while (!atEnd()) {
            const unsigned char ch = static_cast<unsigned char>(peek());
            if (std::isalnum(ch) || ch == '_' || ch >= 0x80) {
                ++pos;
            } else {
                break;
            }
        }

        if (start == pos) fail("expected object key");
        return input.substr(start, pos - start);
    }

    void requireEnd() {
        skipWhitespace();
        if (!atEnd()) fail("unexpected trailing data");
    }

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error("JUSTO parse error at byte " + Utility::uint64ToHexString(static_cast<uint64_t>(pos)) + ": " + message);
    }

private:
    const std::string& input;
    size_t pos;
    size_t end;
};

class JUSTOParser {
private:
    std::unordered_map<std::string, Value> pointers;

    static Value parseNumber(OParser& parser) {
        const size_t length = parser.readLength();
        const char kind = parser.advance();

        if (std::find(::numtypes.begin(), ::numtypes.end(), kind) == ::numtypes.end()) {
            parser.fail("unknown numeric type");
        }

        const std::string_view token = parser.readPayload(length);
        if (token.empty()) parser.fail("numeric payload cannot be empty");

        if (kind == 'f' || kind == 'd') {
            const std::string text(token);
            char* parsedEnd = nullptr;
            const double number = std::strtod(text.c_str(), &parsedEnd);

            if (parsedEnd != text.c_str() + text.size()) {
                parser.fail("invalid double representation");
            }

            if (kind == 'f') return Value::createNumberWithType<float>(static_cast<float>(number), NumericType::FLOAT32);
            return Value::createNumber(number);
        }

        if (kind == 'y' || kind == 's' || kind == 'i' || kind == 'l') {
            int64_t number = 0;
            const char* first = token.data();
            const char* last = first + token.size();
            const auto result = std::from_chars(first, last, number);

            if (result.ec != std::errc{} || result.ptr != last) {
                parser.fail("invalid integer representation or out of range");
            }

            if (kind == 'y') return Value::createNumberWithType<int8_t>(static_cast<int8_t>(number), NumericType::INT8);
            if (kind == 's') return Value::createNumberWithType<int16_t>(static_cast<int16_t>(number), NumericType::INT16);
            if (kind == 'i') return Value::createNumberWithType<int32_t>(static_cast<int32_t>(number), NumericType::INT32);
            return Value::createNumberWithType<int64_t>(number, NumericType::INT64);
        }

        if (kind == 'h') {
            float16_t number{std::string(token)};
            return Value::createNumberWithType<float16_t>(number, NumericType::FLOAT16);
        }
        if (kind == 'b') {
            bfloat16_t number{std::string(token)};
            return Value::createNumberWithType<bfloat16_t>(number, NumericType::BFLOAT16);
        }
        if (kind == 'q') {
            float128_t number{std::string(token)};
            return Value::createNumberWithType<float128_t>(number, NumericType::FLOAT128);
        }
        if (kind == 'o') {
            float256_t number{std::string(token)};
            return Value::createNumberWithType<float256_t>(number, NumericType::FLOAT256);
        }
        if (kind == 'p') {
            float512_t number{std::string(token)};
            return Value::createNumberWithType<float512_t>(number, NumericType::FLOAT512);
        }
        if (kind == 'm') {
            float1024_t number{std::string(token)};
            return Value::createNumberWithType<float1024_t>(number, NumericType::FLOAT1024);
        }

        uint64_t number = 0;
        const char* first = token.data();
        const char* last = first + token.size();
        const auto result = std::from_chars(first, last, number);

        if (result.ec != std::errc{} || result.ptr != last) {
            parser.fail("invalid unsigned integer representation or out of range");
        }

        if (kind == 'Y') return Value::createNumberWithType<uint8_t>(static_cast<uint8_t>(number), NumericType::UINT8);
        if (kind == 'S') return Value::createNumberWithType<uint16_t>(static_cast<uint16_t>(number), NumericType::UINT16);
        if (kind == 'u') return Value::createNumberWithType<uint32_t>(static_cast<uint32_t>(number), NumericType::UINT32);
        if (kind == 'c') return Value::createNumberWithType<uint8_t>(static_cast<uint8_t>(number), NumericType::CUINT8);
        if (kind == 'C') return Value::createNumberWithType<uint16_t>(static_cast<uint16_t>(number), NumericType::CUINT16);
        if (kind == 'v') return Value::createNumberWithType<uint32_t>(static_cast<uint32_t>(number), NumericType::CUINT32);
        if (kind == 'V') return Value::createNumberWithType<uint64_t>(static_cast<uint64_t>(number), NumericType::CUINT64);
        return Value::createNumberWithType<uint64_t>(number, NumericType::UINT64);
    }

    Value parseValue(OParser& parser) {
        parser.skipWhitespace();
        const char tag = parser.advance();

        switch (tag) {
            case 's': {
                const size_t length = parser.readLength();
                return Value::createString(
                    parser.readQuotedPayload('"', length)
                );
            }

            case 'p': {
                const size_t length = parser.readLength();
                const std::string name =
                    parser.readQuotedPayload('\'', length);

                const auto it = pointers.find(name);
                return it != pointers.end() ? it->second : Value::createNull();
            }

            case 'l':
                return parseNumber(parser);

            case 't':
                return Value::createBoolean(true);

            case 'f':
                return Value::createBoolean(false);

            case ';':
                return Value::createNull();

            case 'a':
                return parseArray(parser);

            case 'o':
                return parseObject(parser);

            default:
                parser.fail("unknown value tag");
        }
    }

    Value parseArray(OParser& parser) {
        const size_t bodyLength = parser.readLength();
        if (!parser.match('[')) parser.fail("expected '[' after array length");

        const size_t bodyStart = parserPositionAfterOpen(parser);
        OParser body(parserSource(parser), bodyStart, bodyLength);

        std::vector<Value> elements;
        body.skipWhitespace();

        while (!body.atEnd()) {
            elements.push_back(parseValue(body));
            body.skipWhitespace();

            if (body.atEnd()) break;
            if (!body.match(',')) {
                body.fail("expected ',' between array elements");
            }
            body.skipWhitespace();

            if (body.atEnd()) {
                body.fail("trailing comma is not allowed");
            }
        }

        advanceOuter(parser, bodyLength);
        if (!parser.match(']')) parser.fail("expected ']' after array body");

        return Value::createJsonArray(elements);
    }

    Value parseObject(OParser& parser) {
        const size_t bodyLength = parser.readLength();
        if (!parser.match('{')) parser.fail("expected '{' after object length");

        const size_t bodyStart = parserPositionAfterOpen(parser);
        OParser body(parserSource(parser), bodyStart, bodyLength);

        std::unordered_map<std::string, Value> properties;
        body.skipWhitespace();

        while (!body.atEnd()) {
            const std::string key = body.readIdentifier();
            if (!body.match(':')) body.fail("expected ':' after object key");

            Value value = parseValue(body);
            properties[key] = std::move(value);

            body.skipWhitespace();
            if (body.atEnd()) break;

            if (!body.match(',')) {
                body.fail("expected ',' between object properties");
            }
            body.skipWhitespace();
        }

        advanceOuter(parser, bodyLength);
        if (!parser.match('}')) parser.fail("expected '}' after object body");

        return Value::createJsonObject(properties);
    }

    static const std::string& parserSource(const OParser& parser) {
        return parser.source();
    }

    static size_t parserPositionAfterOpen(const OParser& parser) {
        return parser.position();
    }

    static void advanceOuter(OParser& parser, size_t length) {
        (void)parser.readPayload(length);
    }

    void registerBuiltinPointers() {
        Value nanValue;
        nanValue.type = DataType::NOT_A_NUMBER;
        nanValue.name = "NaN";
        pointers.emplace("nan", nanValue);

        Value infValue;
        infValue.type = DataType::INFINITE;
        infValue.name = "Infinity";
        pointers.emplace("inf", infValue);

        Value negativeInfValue;
        negativeInfValue.type = DataType::NINFINITE;
        negativeInfValue.name = "-Infinity";
        pointers.emplace("-inf", negativeInfValue);
    }

public:
    JUSTOParser() {
        registerBuiltinPointers();
    }

    void registerPointer(const std::string& name, const Value& value) {
        pointers[name] = value;
    }

    Value parse(const std::string& justo) {
        OParser parser(justo);
        Value result = parseValue(parser);
        parser.requireEnd();
        return result;
    }
};

inline std::string valueToJUSTO(const Value& value);

inline std::string encodeLengthPrefixed(
    char tag, char delimiter, const std::string& payload
) {
    return std::string(1, tag) + std::to_string(payload.size()) +
           delimiter + payload + delimiter;
}

inline std::string valueToJUSTO(const Value& value) {
    switch (value.type) {
        case DataType::NUMBER: {
            const std::string payload = value.toNumericString();
            std::string ch = "d";
            switch (value.getNumericType()) {
                case NumericType::INT8:
                    ch = "y";
                    break;
                case NumericType::INT16:
                    ch = "s";
                    break;
                case NumericType::INT32:
                    ch = "i";
                    break;
                case NumericType::INT64:
                    ch = "l";
                    break;
                case NumericType::UINT8:
                    ch = "Y";
                    break;
                case NumericType::UINT16:
                    ch = "S";
                    break;
                case NumericType::UINT32:
                    ch = "u";
                    break;
                case NumericType::UINT64:
                    ch = "L";
                    break;
                case NumericType::CUINT8:
                    ch = "c";
                    break;
                case NumericType::CUINT16:
                    ch = "C";
                    break;
                case NumericType::CUINT32:
                    ch = "v";
                    break;
                case NumericType::CUINT64:
                    ch = "V";
                    break;
                case NumericType::FLOAT16:
                    ch = "h";
                    break;
                case NumericType::BFLOAT16:
                    ch = "b";
                    break;
                case NumericType::FLOAT32:
                    ch = "f";
                    break;
                case NumericType::FLOAT128:
                    ch = "q";
                    break;
                case NumericType::FLOAT256:
                    ch = "o";
                    break;
                case NumericType::FLOAT512:
                    ch = "p";
                    break;
                case NumericType::FLOAT1024:
                    ch = "m";
                    break;
            }
            return "l" + std::to_string(payload.size()) + ch + payload;
        }

        case DataType::HEXADECIMAL:
        case DataType::BINARY:
        case DataType::OCTAL: {
            const std::string payload = value.toNumericString();
            return "l" + std::to_string(payload.size()) + "d" + payload;
        }

        case DataType::STRING:
        case DataType::LINK:
        case DataType::PATH:
            return encodeLengthPrefixed('s', '"', value.string_value);

        case DataType::BOOLEAN:
            return value.boolean_value ? "t" : "f";

        case DataType::NULL_TYPE:
            return ";";

        case DataType::NOT_A_NUMBER:
            return encodeLengthPrefixed('p', '\'', "nan");

        case DataType::INFINITE:
            return encodeLengthPrefixed('p', '\'', "inf");

        case DataType::NINFINITE:
            return encodeLengthPrefixed('p', '\'', "-inf");

        case DataType::JSON_OBJECT: {
            std::string body;
            bool first = true;

            for (const auto& entry : value.properties) {
                if (!first) body += ',';
                first = false;

                body += encodeLengthPrefixed('s', '"', entry.first);
                body += ':';
                body += valueToJUSTO(entry.second.value);
            }

            return "o" + std::to_string(body.size()) + "{" + body + "}";
        }

        case DataType::JSON_ARRAY: {
            std::string body;

            for (size_t i = 0; i < value.array_elements.size(); ++i) {
                if (i != 0) body += ',';
                body += valueToJUSTO(value.array_elements[i]);
            }

            return "a" + std::to_string(body.size()) + "[" + body + "]";
        }

        default:
            return ";";
    }
}

}

#endif

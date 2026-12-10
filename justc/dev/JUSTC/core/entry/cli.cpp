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

#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#include <tuple>
#include <algorithm>
#include "../lexer.h"
#include "../parser.h"
#include "../json.hpp"
#include "../version.h"
#include "../utility.h"
#include "../justo.hpp"
#include "../compiler/justb.hpp"
#include "../loader/justb.hpp"
#include "../justb.hpp"

#ifdef _MSC_VER
    #include <windows.h>

    bool cmd() {
        DWORD processIds[2];
        DWORD count = GetConsoleProcessList(processIds, 2);
        
        return count > 1;
    }
#else
    #include <unistd.h>
    #include <limits.h>
#endif

const char MAGIC[8] = {'J', 'U', 'S', 'T', 'C', 'A', 'P', 'P'};

#pragma pack(push, 1)
struct Footer {
    uint64_t payloadSize;
    char magic[8];
};
#pragma pack(pop)

std::string getSelfPath() {
    #ifdef _WIN32
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        return std::string(path);
    #else
        char path[PATH_MAX];
        ssize_t count = readlink("/proc/self/exe", path, PATH_MAX);
        return std::string(path, (count > 0) ? count : 0);
    #endif
}

inline bool doErrorWindow = false;

void logError(const std::string& error) {
    #ifdef _MSC_VER
    if (!cmd() || doErrorWindow) {
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, error.c_str(), (int)error.length(), NULL, 0);
        std::wstring wMessage(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, error.c_str(), (int)error.length(), &wMessage[0], size_needed);

        MessageBoxW(
            NULL,
            wMessage.c_str(),
            L"JUSTC",
            MB_OK | MB_ICONERROR | MB_TOPMOST
        );
    } else
    #endif
    if (Utility::isGitHubActions()) {
        std::cerr << "::error::" << error << std::endl;
    } else {
        std::cerr << "Error: " << error << std::endl;
    }
}

void logWarning(const std::string& warning) {
    if (Utility::isGitHubActions()) {
        std::cerr << "::warning::" << warning << std::endl;
    } else {
        std::cerr << "Warning: " << warning << std::endl;
    }
}

void throwError(const std::string& error) {
    logError(error);
    std::exit(1);
}

bool buildStandalone(const std::string& outExePath, const std::string& code) {
    std::string selfPath = getSelfPath();
    std::ifstream src(selfPath, std::ios::binary);
    if (!src.is_open()) {
        throwError("Unable to read the file: " + selfPath);
    }
    std::ofstream dst(outExePath, std::ios::binary);
    if (!dst.is_open()) {
        throwError("Unable to write the file: " + outExePath);
    }

    if (!src || !dst) return false;

    dst << src.rdbuf();

    dst.write(code.data(), code.size());

    Footer footer;
    footer.payloadSize = code.size();
    std::memcpy(footer.magic, MAGIC, sizeof(MAGIC));
    dst.write(reinterpret_cast<const char*>(&footer), sizeof(Footer));

    if (!dst.good()) {
        throwError("Error occurred while writing to file: " + outExePath);
    }

    return true;
}

bool loadApp(std::string& outCode) {
    std::string selfPath = getSelfPath();
    std::ifstream file(selfPath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throwError("Unable to read the file: " + selfPath);
    }
    if (!file) return false;

    std::streamsize fileSize = file.tellg();
    if (fileSize < static_cast<std::streamsize>(sizeof(Footer))) return false;

    file.seekg(-static_cast<std::streamoff>(sizeof(Footer)), std::ios::end);
    Footer footer;
    file.read(reinterpret_cast<char*>(&footer), sizeof(Footer));

    if (std::memcmp(footer.magic, MAGIC, sizeof(MAGIC)) != 0) {
        return false;
    }

    outCode.resize(footer.payloadSize);
    file.seekg(-static_cast<std::streamoff>(sizeof(Footer) + footer.payloadSize), std::ios::end);
    file.read(&outCode[0], footer.payloadSize);

    return true;
}

void setupGlobalExceptionHandler() {
    std::set_terminate([]() {
        logError("Terminate called due to uncaught exception");

        auto current = std::current_exception();
        if (current) {
            try {
                std::rethrow_exception(current);
            } catch (const std::exception& e) {
                logError(std::string("Exception: ") + e.what());
            } catch (...) {
                logError("Unknown exception type");
            }
        } else {
            logError("No current exception available");
        }

        std::abort();
    });
}
class OutputRedirector {
private:
    std::streambuf* originalCout;
    std::streambuf* originalCerr;
    std::stringstream silentBuffer;
    bool silent;
    bool redirectErrors;

public:
    OutputRedirector(bool silentMode, bool redirectErrors = false) : silent(silentMode), redirectErrors(redirectErrors) {
        if (silent) {
            originalCout = std::cout.rdbuf();
            std::cout.rdbuf(silentBuffer.rdbuf());

            if (redirectErrors) {
                originalCerr = std::cerr.rdbuf();
                std::cerr.rdbuf(silentBuffer.rdbuf());
            }
        }
    }

    ~OutputRedirector() {
        restore();
    }

    void restore() {
        if (silent) {
            std::cout.rdbuf(originalCout);
            if (redirectErrors) {
                std::cerr.rdbuf(originalCerr);
            }
        }
    }

    void outputError(const std::string& error) {
        if (silent) {
            restore();
            std::cerr << error << std::endl;
            std::cout.rdbuf(silentBuffer.rdbuf());
            if (redirectErrors) {
                std::cerr.rdbuf(silentBuffer.rdbuf());
            }
        } else {
            logError(std::string(error));
        }
    }
};

std::string info() {
    #ifdef JUSTC_NOLUAU
        #ifdef JUSTC_NOCEREAL
            return " build type 3 (build without JUSTB and Luau)";
        #else
            return " build type 1 (build without Luau)";
        #endif
    #elif defined(JUSTC_NOCEREAL)
        return " build type 2 (build without JUSTB)";
    #else
        return " build type 0 (standard build)";
    #endif
}

inline bool doPrint = true;

void printLicense() {
    if (doPrint) {
        doPrint = false;
        std::cout << R"(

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

)" << std::endl;
    }
}

void printVersion() {
    if (doPrint) {
        doPrint = false;
        std::cout << "The JUSTC Programming Language v" << JUSTC_VERSION << info() << std::endl;
        std::cout << "Copyright (c) 2025-2026 JustStudio." << std::endl;
        std::cout << "MIT License." << std::endl;
        std::cout << "https://just.js.org/justc/" << std::endl;
    }
}

void printUsage() {
    if (doPrint) {
        doPrint = false;
        std::cout << R"(

The JUSTC Programming Language v)" << JUSTC_VERSION << info() << R"(

https://just.js.org/justc/

Usage:
  justc interpret            [options] [ script.justc ]            [arguments]
  justc compile   [format]   [options] [ input.justc ]  [ output ] [arguments]
  justc evaluate             [options] [ script ]                  [arguments]
  justc execute              [options] [ input.justb ]
  justc serialize [format]   [options] [ input.justc ]  [ output ] [arguments]
  justc transpile [language] [options] [ input.justc ]  [ output ] [arguments]

  justc json->justc [options] [ input.json ]  [ output.justc ]
  justc json->justo [options] [ input.json ]  [ output.justo ]
  justc justb->justc [options] [ input.justb ] [ output.justc ]
  justc justc->js    [options] [ input.justc ] [ output.js ]    [arguments]
  justc justc->json  [options] [ input.justc ] [ output.json ]  [arguments]
  justc justc->justb [options] [ input.justc ] [ output.justb ] [arguments]
  justc justc->justo [options] [ input.justc ] [ output.justo ] [arguments]
  justc justc->xml   [options] [ input.justc ] [ output.xml ]   [arguments]
  justc justc->yaml  [options] [ input.justc ] [ output.yaml ]  [arguments]
  justc justo->json  [options] [ input.justo ] [ output.json ]
  justc justo->justc [options] [ input.justo ] [ output.justc ]

Options:
  --                                    Indicate the end of JUSTC options
  --async-evaluation                    Asynchronous variable evaluation
  -c, --check                           Validate JUSTC/JUSTO/JUSTB input
  --disallow-javascript                 Disallow JavaScript
  --disallow-luau                       Disallow Luau
  --error-messagebox                    Show MessageBox on error (Windows)
  -h, --help                            Print JUSTC command line options
  --license                             Print JUSTC license
  --no-compression                      Disable compiler output compression
  --no-optimization                     Disable compiler output optimization
  -p, --print                           Print the result
  --raw-version                         Print JUSTC version in "x.y.z" format
  -s, --silent                          Suppress all logs except errors
  -v, --version                         Print JUSTC version

Available formats to compile JUSTC to:
  justb, exe

Available formats to serialize JUSTC to:
  json, justo, xml, yaml

Available languages to transpile JUSTC to:
  js, lua

JS    - JavaScript
JSON  - JavaScript Object Notation
JUSTB - JUSTC's Universal Structuren't Temporary Bytecode
JUSTC - JUSTC's Universal Serialization, Transpilation & Compilation
JUSTO - JUSTC's Universal Simple Text Object
XML   - eXtensible Markup Language
YAML  - YAML Ain't Markup Language

Documentation can be found at https://just.js.org/justc/
Made for Just an Ultimate Site Tool ( https://just.js.org/ )

JUSTC, JUSTB and JUSTO,
licensed under the MIT License.
Copyright (c) 2025-2026 JustStudio.
(The dot in "JustStudio." is part of the name.)
https://just.js.org/justc
https://juststudio.is-a.dev

Dependencies:
  JUSTC is implemented in C++17. Building the project requires a compiler
  supporting C++17 on Linux Ubuntu and C++20 on Windows.
  JUSTC incorporates code from the following open-source projects:

  Core Dependencies (Native Builds - Windows/Ubuntu):
    - Boost by Beman Dawes, Dave Abrahams, and the Boost Community.
      Licensed under the Boost Software License 1.0.
      https://boost.org/
    - bzip2 by Julian Seward - Licensed under the bzip2 and libbzip2 License:
      Copyright (c) 1996-2019 Julian R. Seward.
      https://sourceware.org/git/?p=bzip2.git;a=blob;f=LICENSE;hb=HEAD
    - Cereal by iLab @ USC - Licensed under the BSD-3-Clause License:
      Copyright (c) 2013-2022, Randolph Voorhies, Shane Grant.
      https://github.com/USCiLab/cereal/blob/master/LICENSE
    - CPR by libcpr - Licensed under the MIT License:
      Copyright (c) 2017-2021 Huu Nguyen.
      Copyright (c) 2022 libcpr and many other contributors.
      https://github.com/libcpr/cpr/blob/master/LICENSE
    - ICU by Unicode - Licensed under the UNICODE LICENSE V3:
      Copyright (c) 2016-2025 Unicode, Inc.
      https://github.com/unicode-org/icu/blob/main/LICENSE
    - Luau by Roblox - Licensed under the MIT License:
      Copyright (c) 2019-2025 Roblox Corporation.
      Copyright (c) 1994-2019 Lua.org, PUC-Rio.
      https://github.com/luau-lang/luau/blob/master/LICENSE.txt
    - LZ4 by Yann Collet - Licensed under the BSD-2-Clause License:
      Copyright (c) 2011-2020, Yann Collet. All rights reserved.
      https://github.com/lz4/lz4/blob/dev/lib/LICENSE
    - nlohmann/json by Niels Lohmann - Licensed under the MIT License:
      Copyright (c) 2013-2026 Niels Lohmann.
      https://github.com/nlohmann/json/blob/develop/LICENSE.MIT
    - Promise-cpp by xhawk18 - Licensed under the MIT License:
      Copyright (c) 2018 xhawk18@gmail.com.
      https://github.com/xhawk18/promise-cpp/blob/master/LICENSE.md
    - QuickJS by bellard - Licensed under the MIT License:
      Copyright (c) 2017-2021 Fabrice Bellard.
      Copyright (c) 2017-2021 Charlie Gordon.
      https://github.com/bellard/quickjs/blob/master/LICENSE
    - QuickJS CMake by Rob Loach - Licensed under the MIT License:
      Copyright (c) 2022 Rob Loach.
      https://github.com/RobLoach/quickjs-cmake/blob/master/LICENSE
    - Snappy by Google - Licensed under the BSD-3-Clause License:
      Copyright (c) 2011, Google Inc. All rights reserved.
    - XZ Utils by The XZ Utils authors and contributors.
      Licensing varies by component and version.
      See https://github.com/tukaani-project/xz/blob/master/COPYING
    - zlib by Jean-loup Gailly and Mark Adler.
      Licensed under the zlib License.
      Copyright (c) 1995-2026 Jean-loup Gailly and Mark Adler.
      https://github.com/madler/zlib/blob/develop/LICENSE
    - Zstandard by Meta.
      Dual-licensed under the BSD License or GPLv2.
      Used under the BSD License in JUSTC:
      Copyright (c) Meta Platforms, Inc. and affiliates. All rights reserved.
      https://github.com/facebook/zstd/blob/dev/LICENSE
      https://github.com/facebook/zstd/blob/dev/COPYING

  WebAssembly:
    Does not use CPR (HTTP Requests support via XHR API)
    Does not use nlohmann/json
    Does not use QuickJS and QuickJS CMake
    Does not use ICU (Unicode support via Intl API)

  Build type 1 and build type 3:
    Does not use Luau

  Build type 2 and build type 3:
    Does not use Cereal

Acknowledgements:
  - JavaScript is a trademark of Oracle Corporation.
    For more information, see https://www.oracle.com/legal/trademarks/
  - Special thanks to the authors and maintainers of:
    Boost, bzip2, Cereal, CPR, ICU, Luau, LZ4, nlohmann/json, Promise-cpp,
    QuickJS, QuickJS CMake, Snappy, XZ Utils, zlib and Zstandard
    for their excellent work, which made JUSTC possible.

)" << std::endl;
    }
}

std::string readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throwError("Unable to read the file: " + filename);
    }
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

void writeFile(const std::string& filename, const std::string& content) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throwError("Unable to write the file: " + filename);
    }
    file << content;
    if (!file.good()) {
        throwError("Error occurred while writing to file: " + filename);
    }
}

struct CommandLineFlags {
    bool silent = false;
    bool print = false;
    bool check = false;
    bool async = false;
    bool endOfOptions = false;

    bool allowJS = true;
    bool allowLuau = true;

    bool noCompression = false;
    bool optimization = true;

    bool hasInp = false;

    std::string command;
    std::string format;
    std::string language;
    std::string input;
    std::string output;

    std::vector<std::string> arguments;
};

CommandLineFlags parseArguments(int argc, char* argv[]) {
    CommandLineFlags flags;

    if (argc < 2) {
        printUsage();
        return flags;
    }

    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        args.push_back(argv[i]);
    }

    size_t i = 0;
    bool commandParsed = false;
    int wait = 0; // 1 = compile format; 2 = serialize format; 3 = transpile lang

    while (i < args.size()) {
        const std::string& arg = args[i];

        if (wait == 1 || wait == 2) {
            flags.format = arg;
            ++i;
            wait = 0;
            continue;
        } else if (wait == 3) {
            flags.language = arg;
            ++i;
            wait = 0;
            continue;
        }

        if (arg == "--") {
            flags.endOfOptions = true;
            ++i;
            while (i < args.size()) {
                flags.arguments.push_back(args[i]);
                ++i;
            }
            break;
        }

        if (arg == "-h" || arg == "--help") {
            printUsage();
            flags.hasInp = true;
            ++i;
        } else if (arg == "-v" || arg == "--version") {
            printVersion();
            flags.hasInp = true;
            ++i;
        } else if (arg == "--license") {
            printLicense();
            flags.hasInp = true;
            ++i;
        } else if (arg == "--raw-version") {
            std::cout << JUSTC_VERSION << std::endl;
            flags.hasInp = true;
            ++i;
        } else if (arg == "-s" || arg == "--silent") {
            flags.silent = true;
            ++i;
        } else if (arg == "-p" || arg == "--print") {
            flags.print = true;
            ++i;
        } else if (arg == "-c" || arg == "--check") {
            flags.check = true;
            ++i;
        } else if (arg == "--async-evaluation") {
            flags.async = true;
            ++i;
        } else if (arg == "--disallow-javascript") {
            flags.allowJS = false;
            ++i;
        } else if (arg == "--disallow-luau") {
            flags.allowLuau = false;
            ++i;
        } else if (arg == "--no-compression") {
            flags.noCompression = true;
            ++i;
        } else if (arg == "--no-optimization") {
            flags.optimization = false;
            ++i;
        } else if (arg == "--error-messagebox") {
            doErrorWindow = true;
            ++i;
        } else if (arg[0] == '-') {
            throwError("Unknown option: " + arg);
        } else {
            if (!commandParsed) {
                flags.command = arg;
                commandParsed = true;
                if (arg == "compile") {
                    wait = 1;
                } else if (arg == "serialize") {
                    wait = 2;
                } else if (arg == "transpile") {
                    wait = 3;
                }
                ++i;
            } else if (flags.input.empty()) {
                flags.input = arg;
                ++i;
            } else if (flags.output.empty()) {
                flags.output = arg;
                ++i;
            } else {
                flags.arguments.push_back(arg);
                ++i;
            }
        }
    }

    if (wait != 0) {
        printUsage();
        return flags;
    }

    return flags;
}

std::string getOutputFormat(const std::string& format) {
    if (format == "json" || format == "justo" || format == "xml" || format == "yaml") {
        return format;
    }
    return "json";
}

std::string serializeResult(const ParseResult& result, const std::string& format) {
    if (format == "xml") {
        return XmlSerializer::serialize(result);
    } else if (format == "yaml") {
        return YamlSerializer::serialize(result);
    } else if (format == "justo") {
        return JUSTOSerializer::serialize(result);
    } else {
        return JsonSerializer::serialize(result);
    }
}

auto lexer(std::string code) {
    try {
        return Lexer::parse(code);
    } catch (const std::exception& e) {
        throwError(std::string(e.what()) + "\n\nJUSTC v" + JUSTC_VERSION);
    }
}

void handleExecute(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for execution");
    }

    std::string code = readFile(flags.input);
    auto lexerResult = lexer(code);
    ParseResult result = Parser::parseTokens(lexerResult.second, true, flags.async, code, flags.allowJS, flags.allowJS, flags.input, "script", flags.allowLuau, flags.allowLuau, false);

    if (!result.error.empty()) {
        throwError(result.error);
    }

    if (flags.print) {
        std::cout << serializeResult(result, "json") << std::endl;
    }
}

void handleSerialize(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for serialization");
    }

    std::string format = getOutputFormat(flags.format);
    std::string code = readFile(flags.input);
    auto lexerResult = lexer(code);
    ParseResult result = Parser::parseTokens(lexerResult.second, false, flags.async, code, flags.allowJS, flags.allowJS, flags.input, "script", flags.allowLuau, flags.allowLuau, false);

    if (!result.error.empty()) {
        throwError(result.error);
    }

    std::string serialized = serializeResult(result, format);

    if (!flags.output.empty()) {
        writeFile(flags.output, serialized);
    } else {
        std::cout << serialized << std::endl;
    }
}

void handleCompileJustb(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for compilation");
    }

    std::string code = readFile(flags.input);
    auto lexerResult = lexer(code);
    ParseResult result = Parser::parseTokens(lexerResult.second, true, flags.async, code, flags.allowJS, flags.allowJS, flags.input, "script", flags.allowLuau, flags.allowLuau, true);

    if (!result.error.empty()) {
        throwError(result.error);
    }

    std::stringstream ss;
    if (!JustbCompiler::compile(result, ss, flags.noCompression, flags.optimization, true, code, flags.input)) {
        throwError("Failed to compile to JUSTB");
    }

    if (!flags.output.empty()) {
        if (flags.format == "exe") {
            buildStandalone(flags.output, ss.str());
        } else writeFile(flags.output, ss.str());
    } else {
        logWarning("No output file specified for " + std::string(flags.format == "exe" ? "executable" : "JUSTB") + " compilation");
    }
}

void handleExecuteJustb(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for JUSTB execution");
    }

    std::string data = readFile(flags.input);
    std::stringstream ss(data);
    ParseResult result = JustbLoader::load(ss);

    if (!result.error.empty()) {
        throwError(result.error);
    }

    if (flags.print) {
        std::cout << JsonSerializer::serialize(result) << std::endl;
    }
}

void handleCheck(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for validation");
    }

    std::string ext = flags.input.substr(flags.input.find_last_of('.') + 1);

    if (ext == "justc") {
        std::string code = readFile(flags.input);
        auto lexerResult = lexer(code);
        ParseResult result = Parser::parseTokens(lexerResult.second, false, flags.async, code, flags.allowJS, flags.allowJS, flags.input, "script", flags.allowLuau, flags.allowLuau, false);

        if (!result.error.empty()) {
            throwError(result.error);
        }
    } else if (ext == "justb") {
        std::string data = readFile(flags.input);
        std::stringstream ss(data);
        JUSTB::Header header;
        if (!JUSTB::readHeader(ss, header) || !JUSTB::validateHeader(header)) {
            throwError("Invalid JUSTB file: " + flags.input);
        }
    } else if (ext != "justo") {
        throwError("Unsupported file type for validation: " + ext);
    }
}

void handleJsonToJustc(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for JSON to JUSTC conversion");
    }

    std::string json = readFile(flags.input);
    std::string justc = JsonParser::stringify(json);
    
    if (!flags.output.empty()) {
        writeFile(flags.output, justc);
    }

    if (flags.print) {
        std::cout << justc << std::endl;
    }
}

void handleJsonToJusto(const CommandLineFlags& flags) {
    if (flags.input.empty()) {
        throwError("No input file specified for JSON to JUSTO conversion");
    }

    std::string json = readFile(flags.input);
    std::string justc = JsonParser::stringify(json);
    auto lexerResult = lexer(justc);
    ParseResult result = Parser::parseTokens(lexerResult.second, false, flags.async, justc, flags.allowJS, flags.allowJS, flags.input, "script", flags.allowLuau, flags.allowLuau, false);
    std::string justo = serializeResult(result, "justo");

    if (!flags.output.empty()) {
        writeFile(flags.output, justo);
    }

    if (flags.print) {
        std::cout << justo << std::endl;
    }
}

#ifdef _MSC_VER
    void app() {
        std::string code = R"(
local Window window;
)";
        auto lexerResult = lexer(code);
        ParseResult result = Parser::parseTokens(lexerResult.second, true, false, code, true, true, "<app>", "script", true, true, false);

        if (!result.error.empty()) {
            throwError(result.error);
        }
    }
#endif

int main(int argc, char* argv[]) {
    setupGlobalExceptionHandler();
    OutputRedirector* outputRedirector = nullptr;

    std::string appstr;

    try {
        if (loadApp(appstr)) {
            #ifdef _MSC_VER
                if (!cmd()) {
                    HWND hWnd = GetConsoleWindow();
                    if (hWnd != nullptr) {
                        ShowWindow(hWnd, SW_HIDE); 
                    }
                    FreeConsole();
                }
            #endif

            std::stringstream appss(appstr);
            ParseResult result = JustbLoader::load(appss);
            
            if (!result.error.empty()) throwError(result.error);
            else return 0;
        } else {
            #ifdef _MSC_VER
                if (!cmd()) {
                    HWND hWnd = GetConsoleWindow();
                    if (hWnd != nullptr) {
                        ShowWindow(hWnd, SW_HIDE); 
                    }
                    FreeConsole();

                    app();
                    return 0;
                }
            #endif

            CommandLineFlags flags = parseArguments(argc, argv);

            if (flags.silent) {
                outputRedirector = new OutputRedirector(true, false);
            }

            if (flags.input.empty() && !flags.hasInp) {
                printUsage();
                return 1;
            }

            if (flags.command == "interpret") {
                handleExecute(flags);
            } else if (flags.command == "execute") {
                handleExecuteJustb(flags);
            } else if (flags.command == "serialize") {
                handleSerialize(flags);
            } else if (flags.command == "compile") {
                if (flags.format == "justb" || flags.format == "exe") {
                    handleCompileJustb(flags);
                } else {
                    throwError("Unknown compile format: " + flags.format);
                }
            } else if (flags.command == "evaluate") {
                std::string code = flags.input;
                auto lexerResult = lexer(code);
                ParseResult result = Parser::parseTokens(lexerResult.second, true, flags.async, code, flags.allowJS, flags.allowJS, "<eval>", "script", flags.allowLuau, flags.allowLuau, false);

                if (!result.error.empty()) {
                    throwError(result.error);
                }

                if (flags.print) {
                    std::cout << JsonSerializer::serialize(result) << std::endl;
                }
            } else if (flags.command == "check" || flags.check) {
                handleCheck(flags);
            } else if (flags.command == "json->justc") {
                handleJsonToJustc(flags);
            } else if (flags.command == "json->justo") {
                handleJsonToJusto(flags);
            } else if (
                flags.command == "justc->json" ||
                flags.command == "justc->justo" ||
                flags.command == "justc->xml" ||
                flags.command == "justc->yaml"
            ) {
                size_t pos = flags.command.find("->");
                if (pos != std::string::npos) {
                    std::string format = flags.command.substr(pos + 2);
                    flags.format = format;
                    handleSerialize(flags);
                } else {
                    throwError("Invalid command format");
                }
            } else {
                if (!flags.input.empty()) {
                    handleExecute(flags);
                } else if (!flags.hasInp) {
                    printUsage();
                    return 1;
                }
            }
            
            if (outputRedirector) {
                outputRedirector->restore();
                delete outputRedirector;
            }
        }
    } catch (const std::exception& e) {
        logError(e.what());
        return 1;
    } catch (...) {
        logError("Unknown fatal error");
        return 1;
    }
    
    return 0;
}

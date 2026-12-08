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

#ifndef MATH_HPP
#define MATH_HPP

#include <string>
#include <vector>
#include <cmath>
#include <random>
#include <type_traits>
#include <initializer_list>
#include <stdexcept>
#include <algorithm>
#include <cstdint>
#include <limits>
#include "../../parser.h"

class Math {
private:
    static std::random_device rd;
    static std::mt19937 gen;

public:
    template<typename... Args>
    static double Min(Args... args) {
        static_assert(sizeof...(args) > 0, "math.min requires at least one argument");
        return minRecursive(args...);
    }

    static double Min(const std::vector<double>& values);

    template<typename... Args>
    static double Max(Args... args) {
        static_assert(sizeof...(args) > 0, "math.max requires at least one argument");
        return maxRecursive(args...);
    }

    static double Max(const std::vector<double>& values);

    static Value Abs(Value x) {
        if (static_cast<bool>(x.numeric_data)) {
            switch (x.getNumericType()) {
                case NumericType::FLOAT32:
                    return Value::createNumberWithType(static_cast<float>(std::abs(x.getNumericValue<float>())), NumericType::FLOAT32);
                case NumericType::NONE:
                case NumericType::FLOAT64:
                    return Value::createNumberWithType(std::abs(x.getNumericValue<double>()), NumericType::FLOAT64);
                case NumericType::BIGNUM:
                    return Value::createNumberWithType(std::abs(x.getNumericValue<long double>()), NumericType::BIGNUM);
                case NumericType::INT8:
                    return Value::createNumberWithType(static_cast<int8_t>(std::abs(x.getNumericValue<int8_t>())), NumericType::INT8);
                case NumericType::INT16:
                    return Value::createNumberWithType(static_cast<int16_t>(std::abs(x.getNumericValue<int16_t>())), NumericType::INT16);
                case NumericType::INT32:
                    return Value::createNumberWithType(static_cast<int32_t>(std::abs(x.getNumericValue<int32_t>())), NumericType::INT32);
                case NumericType::INT64:
                    return Value::createNumberWithType(static_cast<int64_t>(std::abs(x.getNumericValue<int64_t>())), NumericType::INT64);
                #if JUSTC_HAS_INT128
                    case NumericType::INT128: {
                        const __int128 value = x.getNumericValue<__int128>();

                        if (value == std::numeric_limits<__int128>::min()) {
                            throw std::runtime_error("math.abs: integer overflow");
                        }

                        return Value::createNumberWithType(
                            value < 0 ? -value : value,
                            NumericType::INT128
                        );
                    }
                #endif
                default:
                    return x; // uint, cuint
            }
        } else {
            return Value::createNumber(std::abs(x.number_value));
        }
    }

    #ifndef MATH_UNARY_FUNC
        #define MATH_UNARY_FUNC(NAME, OP) \
        static Value NAME(const Value& x) { \
            if (static_cast<bool>(x.numeric_data)) { \
                NumericType t = x.getNumericType(); \
                switch (t) { \
                    case NumericType::FLOAT32: \
                        return Value::createNumberWithType( \
                            static_cast<float>(OP(x.getNumericValue<float>())), t); \
                    case NumericType::BIGNUM: \
                        return Value::createNumberWithType( \
                            OP(x.getNumericValue<long double>()), t); \
                    case NumericType::INT8: \
                        return Value::createNumberWithType( \
                            static_cast<int8_t>(OP(x.getNumericValue<int8_t>())), t); \
                    case NumericType::INT16: \
                        return Value::createNumberWithType( \
                            static_cast<int16_t>(OP(x.getNumericValue<int16_t>())), t); \
                    case NumericType::INT32: \
                        return Value::createNumberWithType( \
                            static_cast<int32_t>(OP(x.getNumericValue<int32_t>())), t); \
                    case NumericType::INT64: \
                        return Value::createNumberWithType( \
                            static_cast<int64_t>(OP(x.getNumericValue<int64_t>())), t); \
                    case NumericType::UINT8: \
                    case NumericType::CUINT8: \
                        return Value::createNumberWithType( \
                            static_cast<uint8_t>(OP(x.getNumericValue<uint8_t>())), t); \
                    case NumericType::UINT16: \
                    case NumericType::CUINT16: \
                        return Value::createNumberWithType( \
                            static_cast<uint16_t>(OP(x.getNumericValue<uint16_t>())), t); \
                    case NumericType::UINT32: \
                    case NumericType::CUINT32: \
                        return Value::createNumberWithType( \
                            static_cast<uint32_t>(OP(x.getNumericValue<uint32_t>())), t); \
                    case NumericType::UINT64: \
                    case NumericType::CUINT64: \
                        return Value::createNumberWithType( \
                            static_cast<uint64_t>(OP(x.getNumericValue<uint64_t>())), t); \
                    default: \
                        return Value::createNumberWithType( \
                            OP(x.getNumericValue<double>()), NumericType::FLOAT64); \
                } \
            } else { \
                return Value::createNumber(OP(x.number_value)); \
            } \
        }
    #endif

    MATH_UNARY_FUNC(Sin, std::sin)
    MATH_UNARY_FUNC(Cos, std::cos)
    MATH_UNARY_FUNC(Tan, std::tan)
    MATH_UNARY_FUNC(Asin, std::asin)
    MATH_UNARY_FUNC(Acos, std::acos)
    MATH_UNARY_FUNC(Atan, std::atan)
    MATH_UNARY_FUNC(Ceil, std::ceil)
    MATH_UNARY_FUNC(Floor, std::floor)
    MATH_UNARY_FUNC(Round, std::round)

    static double Atan2(double y, double x);

    static double Random();
    static double Random(double min, double max);

    static double Pow(double base, double exponent);
    static double Sqrt(double x);
    static double Exp(double x);
    static double Log(double x);
    static double Log10(double x);

    static double Clamp(double value, double min, double max);
    static double Lerp(double start, double end, double t);
    static double Sign(double x);
    static bool IsPrime(int n);
    static long long Factorial(int n);
    static double Hypot(double x, double y);
    static double ToDegrees(double radians);
    static double ToRadians(double degrees);

    static constexpr double PI = 3.14159265358979323846;
    static constexpr double E = 2.71828182845904523536;
    static constexpr double LN2 = 0.6931471805599453;
    static constexpr double LN10 = 2.302585092994046;
    static constexpr double SQRT2 = 1.4142135623730951;
    static constexpr double SQRT1_2 = 0.7071067811865476;
    static constexpr double LOG2E = 1.4426950408889634;
    static constexpr double LOG10E = 0.4342944819032518;

    inline static const float128_t PI128 = boost::math::constants::pi<float128_t>();
    inline static const float256_t PI256 = boost::math::constants::pi<float256_t>();
    inline static const float512_t PI512 = boost::math::constants::pi<float512_t>();
    inline static const float1024_t PI1024 = boost::math::constants::pi<float1024_t>();

    inline static const float128_t E128 = boost::math::constants::e<float128_t>();
    inline static const float256_t E256 = boost::math::constants::e<float256_t>();
    inline static const float512_t E512 = boost::math::constants::e<float512_t>();
    inline static const float1024_t E1024 = boost::math::constants::e<float1024_t>();

    inline static const float1024_t HALF = boost::math::constants::half<float1024_t>();                                                     // 1/2
    inline static const float1024_t THIRD = boost::math::constants::third<float1024_t>();                                                   // 1/3
    inline static const float1024_t TWO_THIRDS = boost::math::constants::two_thirds<float1024_t>();                                         // 2/3
    inline static const float1024_t THREE_QUARTERS = boost::math::constants::three_quarters<float1024_t>();                                 // 3/4
    inline static const float1024_t SQRT_TWO = boost::math::constants::root_two<float1024_t>();                                             // √2           // Equivalent to POSIX constant M_SQRT2
    inline static const float1024_t SQRT_THREE = boost::math::constants::root_three<float1024_t>();                                         // √3
    inline static const float1024_t HALF_SQRT_TWO = boost::math::constants::half_root_two<float1024_t>();                                   // √2/2
    inline static const float1024_t LN_TWO = boost::math::constants::ln_two<float1024_t>();                                                 // ln(2)        // Equivalent to POSIX constant M_LN2
    inline static const float1024_t LN_TEN = boost::math::constants::ln_ten<float1024_t>();                                                 // ln(10)       // Equivalent to POSIX constant M_LN10
    inline static const float1024_t LN_LN_TWO = boost::math::constants::ln_ln_two<float1024_t>();                                           // ln(ln(2))    // Gumbel distribution median
    inline static const float1024_t SQRT_LN_FOUR = boost::math::constants::root_ln_four<float1024_t>();                                     // √ln(4)
    inline static const float1024_t ONE_DIV_SQRT_TWO = boost::math::constants::one_div_root_two<float1024_t>();                             // 1/√2         // Equivalent to POSIX constant M_SQRT1_2
    inline static const float1024_t HALF_PI = boost::math::constants::half_pi<float1024_t>();                                               // π/2          // Equivalent to POSIX constant M_PI2
    inline static const float1024_t THIRD_PI = boost::math::constants::third_pi<float1024_t>();                                             // π/3
    inline static const float1024_t QUARTER_PI = boost::math::constants::quarter_pi<float1024_t>();                                         // π/4          // Equivalent to POSIX constant M_PI_4
    inline static const float1024_t SIXTH_PI = boost::math::constants::sixth_pi<float1024_t>();                                             // π/6
    inline static const float1024_t TWO_PI = boost::math::constants::two_pi<float1024_t>();                                                 // 2π
    inline static const float1024_t TAU = boost::math::constants::tau<float1024_t>();                                                       // τ            // Equal to 2π                              // https://en.wikipedia.org/wiki/Turn_(angle)#Tau_proposals
    inline static const float1024_t TWO_THIRDS_PI = boost::math::constants::two_thirds_pi<float1024_t>();                                   // 2/3π         // Volume of a hemi-sphere = 4/3πr³         // https://en.wikipedia.org/wiki/Sphere#Volume_of_a_sphere
    inline static const float1024_t THREE_QUARTERS_PI = boost::math::constants::three_quarters_pi<float1024_t>();                           // 3/4π
    inline static const float1024_t FOUR_THIRDS_PI = boost::math::constants::four_thirds_pi<float1024_t>();                                 // 4/3π         // Volume of a sphere = 4/3πr³              // https://en.wikipedia.org/wiki/Sphere#Volume_of_a_sphere
    inline static const float1024_t ONE_DIV_TWO_PI = boost::math::constants::one_div_two_pi<float1024_t>();                                 // 1/(2π)
    inline static const float1024_t SQRT_PI = boost::math::constants::root_pi<float1024_t>();                                               // √π
    inline static const float1024_t SQRT_HALF_PI = boost::math::constants::root_half_pi<float1024_t>();                                     // √π/2
    inline static const float1024_t SQRT_TWO_PI = boost::math::constants::root_two_pi<float1024_t>();                                       // √π*2
    inline static const float1024_t ONE_DIV_PI = boost::math::constants::one_div_pi<float1024_t>();                                         // 1/π          // Equivalent to POSIX constant M_1_PI
    inline static const float1024_t TWO_DIV_PI = boost::math::constants::two_div_pi<float1024_t>();                                         // 2/π          // Equivalent to POSIX constant M_2_PI
    inline static const float1024_t ONE_DIV_SQRT_PI = boost::math::constants::one_div_root_pi<float1024_t>();                               // 1/√π
    inline static const float1024_t TWO_DIV_SQRT_PI = boost::math::constants::two_div_root_pi<float1024_t>();                               // 2/√π         // Equivalent to POSIX constant M_2_SQRTPI
    inline static const float1024_t ONE_DIV_SQRT_TWO_PI = boost::math::constants::one_div_root_two_pi<float1024_t>();                       // 1/√(2π)
    inline static const float1024_t SQRT_ONE_DIV_PI = boost::math::constants::root_one_div_pi<float1024_t>();                               // √(1/π)
    inline static const float1024_t PI_MINUS_THREE = boost::math::constants::pi_minus_three<float1024_t>();                                 // π-3
    inline static const float1024_t FOUR_MINUS_PI = boost::math::constants::four_minus_pi<float1024_t>();                                   // 4-π
    inline static const float1024_t PI_POW_E = boost::math::constants::pi_pow_e<float1024_t>();                                             // πᵉ
 // inline static const float1024_t LOG_PI = boost::math::constants::log_pi<float1024_t>();                                                 // ln(π)
    inline static const float1024_t PI_SQUARED = boost::math::constants::pi_sqr<float1024_t>();                                             // π²
    inline static const float1024_t PI_SQUARED_DIV_SIX = boost::math::constants::pi_sqr_div_six<float1024_t>();                             // π²/6
    inline static const float1024_t PI_CUBED = boost::math::constants::pi_cubed<float1024_t>();                                             // π³
    inline static const float1024_t CBRT_PI = boost::math::constants::cbrt_pi<float1024_t>();                                               // ∛π
    inline static const float1024_t ONE_DIV_CBRT_PI = boost::math::constants::one_div_cbrt_pi<float1024_t>();                               // 1/∛π
    inline static const float1024_t EXP_MINUS_HALF = boost::math::constants::exp_minus_half<float1024_t>();                                 // e⁻⅟²
    inline static const float1024_t E_POW_PI = boost::math::constants::e_pow_pi<float1024_t>();                                             // e^π
    inline static const float1024_t SQRT_E = boost::math::constants::root_e<float1024_t>();                                                 // √e
    inline static const float1024_t LOG10_E = boost::math::constants::log10_e<float1024_t>();                                               // log10(e)     // Equivalent to POSIX constant M_LOG10E
    inline static const float1024_t ONE_DIV_LOG10_E = boost::math::constants::one_div_log10_e<float1024_t>();                               // 1/log10(e)
    inline static const float1024_t LOG2_E = boost::math::constants::log2_e<float1024_t>();                                                 // log2(e)      // Equivalent to POSIX constant M_LOG2E
    inline static const float1024_t DEGREE = boost::math::constants::degree<float1024_t>();                                                 // radians=π/180
    inline static const float1024_t RADIAN = boost::math::constants::radian<float1024_t>();                                                 // degrees=180/π
    inline static const float1024_t SIN_ONE = boost::math::constants::sin_one<float1024_t>();                                               // sin(1)
    inline static const float1024_t COS_ONE = boost::math::constants::cos_one<float1024_t>();                                               // cos(1)
    inline static const float1024_t SINH_ONE = boost::math::constants::sinh_one<float1024_t>();                                             // sinh(1)
    inline static const float1024_t COSH_ONE = boost::math::constants::cosh_one<float1024_t>();                                             // cosh(1)
    inline static const float1024_t PHI = boost::math::constants::phi<float1024_t>();                                                       // (1+√5)/2
    inline static const float1024_t LN_PHI = boost::math::constants::ln_phi<float1024_t>();                                                 // ln(φ)
    inline static const float1024_t ONE_DIV_LN_PHI = boost::math::constants::one_div_ln_phi<float1024_t>();                                 // 1/ln(φ)
    inline static const float1024_t EULER = boost::math::constants::euler<float1024_t>();                                                   // euler                                                    // https://en.wikipedia.org/wiki/Euler%27s_constant
    inline static const float1024_t ONE_DIV_EULER = boost::math::constants::one_div_euler<float1024_t>();                                   // 1/euler                                                  // https://en.wikipedia.org/wiki/Euler%27s_constant
    inline static const float1024_t EULER_SQUARED = boost::math::constants::euler_sqr<float1024_t>();                                       // euler²                                                   // https://en.wikipedia.org/wiki/Euler%27s_constant
    inline static const float1024_t ZETA_TWO = boost::math::constants::zeta_two<float1024_t>();                                             // ζ(2)                                                     // https://en.wikipedia.org/wiki/Riemann_zeta_function
    inline static const float1024_t ZETA_THREE = boost::math::constants::zeta_three<float1024_t>();                                         // ζ(3)                                                     // https://en.wikipedia.org/wiki/Riemann_zeta_function
    inline static const float1024_t CATALAN = boost::math::constants::catalan<float1024_t>();                                               // K                                                        // https://mathworld.wolfram.com/CatalansConstant.html
    inline static const float1024_t GLAISHER = boost::math::constants::glaisher<float1024_t>();                                             // A                                                        // https://oeis.org/A074962/constant
    inline static const float1024_t KHINCHIN = boost::math::constants::khinchin<float1024_t>();                                             // k                                                        // https://oeis.org/A002210/constant
    inline static const float1024_t EXTREME_VALUE_SKEWNESS = boost::math::constants::extreme_value_skewness<float1024_t>();                 // 12√6 ζ(3)/ π³
    inline static const float1024_t RAYLEIGH_DISTRIBUTION_SKEWNESS = boost::math::constants::rayleigh_skewness<float1024_t>();              // 2√π(π-3)/(4-π)^(3/2)
    inline static const float1024_t RAYLEIGH_DISTRIBUTION_KURTOSIS_EXCESS = boost::math::constants::rayleigh_kurtosis_excess<float1024_t>();// -(6π²-24π+16)/(4-π)²                                     // http://en.wikipedia.org/wiki/Rayleigh_distribution
    inline static const float1024_t RAYLEIGH_DISTRIBUTION_KURTOSIS = boost::math::constants::rayleigh_kurtosis<float1024_t>();              // 3+(6π²-24π+16)/(4-π)²
    inline static const float1024_t FIRST_FEIGENBAUM = boost::math::constants::first_feigenbaum<float1024_t>();                             // 4.6692016                                                // https://en.wikipedia.org/wiki/Feigenbaum_constants
    inline static const float1024_t PLASTIC = boost::math::constants::plastic<float1024_t>();                                               // Real solution of x³ = x + 1                              // https://en.wikipedia.org/wiki/Plastic_ratio
    inline static const float1024_t GAUSS = boost::math::constants::gauss<float1024_t>();                                                   // Reciprocal of agm(1, √2)                                 // https://en.wikipedia.org/wiki/Gauss%27s_constant
    inline static const float1024_t DOTTIE = boost::math::constants::dottie<float1024_t>();                                                 // Solution of cos(x) = x                                   // https://en.wikipedia.org/wiki/Dottie_number
    inline static const float1024_t RECIPROCAL_FIBONACCI = boost::math::constants::reciprocal_fibonacci<float1024_t>();                     // Sum of reciprocals of Fibonacci numbers                  // https://en.wikipedia.org/wiki/Reciprocal_Fibonacci_constant
    inline static const float1024_t LAPLACE_LIMIT = boost::math::constants::laplace_limit<float1024_t>();                                   // .6627434193                                              // https://en.wikipedia.org/wiki/Laplace_limit

    static double ParseNum(const std::string& str, int radix) {
        if (radix < 2 || radix > 64) {
            throw std::runtime_error("Radix must be between 2 and 64");
        }

        if (str.empty()) return 0.0;

        size_t start = 0;
        bool negative = false;
        if (str[0] == '-') {
            negative = true;
            start = 1;
        } else if (str[0] == '+') {
            start = 1;
        }

        double result = 0.0;

        for (size_t i = start; i < str.length(); i++) {
            char c = str[i];
            int digit;

            if (c >= '0' && c <= '9') {
                digit = c - '0';
            } else if (c >= 'a' && c <= 'z') {
                digit = 10 + (c - 'a');
            } else if (c >= 'A' && c <= 'Z') {
                digit = 10 + (c - 'A');
            } else if (c == '+') {
                digit = 62;
            } else if (c == '/') {
                digit = 63;
            } else if (c == '.' || c == ',') {
                break;
            } else {
                throw std::runtime_error("Invalid character for radix " + std::to_string(radix));
            }

            if (digit >= radix) {
                throw std::runtime_error("Digit '" + std::string(1, c) + "' out of range for radix " + std::to_string(radix));
            }

            result = result * radix + digit;
        }

        return negative ? -result : result;
    }

private:
    template<typename T>
    static double minRecursive(T value) {
        return static_cast<double>(value);
    }

    template<typename T, typename... Args>
    static double minRecursive(T first, T second, Args... args) {
        return minRecursive(std::min(static_cast<double>(first), static_cast<double>(second)), args...);
    }

    template<typename T>
    static double maxRecursive(T value) {
        return static_cast<double>(value);
    }

    template<typename T, typename... Args>
    static double maxRecursive(T first, T second, Args... args) {
        return maxRecursive(std::max(static_cast<double>(first), static_cast<double>(second)), args...);
    }
};

#endif

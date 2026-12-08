#include "floating_point.hpp"

#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace rv {
namespace {

using IT = InstructionType;

constexpr uint32_t sign_mask            = 1u << 31;
constexpr uint32_t quiet_nan_bit        = 1u << 22;
constexpr uint32_t smallest_normal_bits = 1u << 23;
constexpr uint32_t infinity_bits        = 0x7f800000;
constexpr uint32_t canonical_nan_bits   = infinity_bits | quiet_nan_bit;

constexpr uint32_t flag_inexact        = 1u << 0;
constexpr uint32_t flag_underflow      = 1u << 1;
constexpr uint32_t flag_overflow       = 1u << 2;
constexpr uint32_t flag_divide_by_zero = 1u << 3;
constexpr uint32_t flag_invalid        = 1u << 4;

constexpr uint32_t class_negative_infinity  = 1u << 0;
constexpr uint32_t class_negative_normal    = 1u << 1;
constexpr uint32_t class_negative_subnormal = 1u << 2;
constexpr uint32_t class_negative_zero      = 1u << 3;
constexpr uint32_t class_positive_zero      = 1u << 4;
constexpr uint32_t class_positive_subnormal = 1u << 5;
constexpr uint32_t class_positive_normal    = 1u << 6;
constexpr uint32_t class_positive_infinity  = 1u << 7;
constexpr uint32_t class_signaling_nan      = 1u << 8;
constexpr uint32_t class_quiet_nan          = 1u << 9;

static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float) == sizeof(uint32_t));

uint32_t magnitude(uint32_t bits) { return bits & ~sign_mask; }
bool is_nan(uint32_t bits) { return magnitude(bits) > infinity_bits; }
bool is_signaling(uint32_t bits) { return is_nan(bits) && (bits & quiet_nan_bit) == 0; }

class FloatEnvironment {
public:
    explicit FloatEnvironment(uint8_t rm) {
        constexpr std::array modes{FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD};
        if (rm >= modes.size()) throw std::runtime_error("Unsupported floating-point rounding mode");
        std::feholdexcept(&saved_);
        std::fesetround(modes[rm]);
    }

    ~FloatEnvironment() { std::fesetenv(&saved_); }
    FloatEnvironment(const FloatEnvironment&) = delete;
    FloatEnvironment& operator=(const FloatEnvironment&) = delete;

    uint32_t flags() const {
        const int raised = std::fetestexcept(FE_ALL_EXCEPT);
        return (raised & FE_INEXACT   ? flag_inexact        : 0u) |
               (raised & FE_UNDERFLOW ? flag_underflow      : 0u) |
               (raised & FE_OVERFLOW  ? flag_overflow       : 0u) |
               (raised & FE_DIVBYZERO ? flag_divide_by_zero : 0u) |
               (raised & FE_INVALID   ? flag_invalid        : 0u);
    }

private:
    std::fenv_t saved_{};
};

FloatingResult to_integer(uint32_t bits, bool signed_result, const FloatEnvironment& env) {
    using SignedLimits = std::numeric_limits<int32_t>;
    using UnsignedLimits = std::numeric_limits<uint32_t>;

    const int64_t minimum = signed_result ? SignedLimits::min() : int64_t{UnsignedLimits::min()};
    const int64_t maximum = signed_result ? SignedLimits::max() : int64_t{UnsignedLimits::max()};
    if (is_nan(bits)) return {static_cast<uint32_t>(maximum), flag_invalid};

    const double rounded = std::rint(std::bit_cast<float>(bits));
    if (rounded < minimum) return {static_cast<uint32_t>(minimum), flag_invalid};
    if (rounded > maximum) return {static_cast<uint32_t>(maximum), flag_invalid};

    return {static_cast<uint32_t>(static_cast<int64_t>(rounded)), env.flags()};
}

uint32_t classify(uint32_t bits) {
    const auto value    = magnitude(bits);
    const bool negative = (bits & sign_mask) != 0;

    if (is_nan(bits))                 return is_signaling(bits) ? class_signaling_nan : class_quiet_nan;
    if (value == infinity_bits)       return negative ? class_negative_infinity : class_positive_infinity;
    if (value == 0)                   return negative ? class_negative_zero : class_positive_zero;
    if (value < smallest_normal_bits) return negative ? class_negative_subnormal : class_positive_subnormal;

    return negative ? class_negative_normal : class_positive_normal;
}

FloatingResult minmax(IT type, uint32_t lhs, uint32_t rhs) {
    const uint32_t flags = is_signaling(lhs) || is_signaling(rhs) ? flag_invalid : 0;
    if (is_nan(lhs)) return {is_nan(rhs) ? canonical_nan_bits : rhs, flags};
    if (is_nan(rhs)) return {lhs, flags};
    const bool min = type == IT::FMIN_S;
    if ((magnitude(lhs) | magnitude(rhs)) == 0) return {min ? (lhs | rhs) : (lhs & rhs), flags};

    const bool less = std::bit_cast<float>(lhs) < std::bit_cast<float>(rhs);
    return {less == min ? lhs : rhs, flags};
}

FloatingResult compare(IT type, uint32_t lhs, uint32_t rhs) {
    if (is_nan(lhs) || is_nan(rhs)) {
        return {0, type != IT::FEQ_S || is_signaling(lhs) || is_signaling(rhs) ? flag_invalid : 0};
    }
    const float a = std::bit_cast<float>(lhs);
    const float b = std::bit_cast<float>(rhs);
    if (type == IT::FEQ_S) return {a == b};
    if (type == IT::FLT_S) return {a < b};
    return {a <= b};
}

float fused_multiply_add(IT type, uint32_t lhs_bits, uint32_t rhs_bits, uint32_t addend_bits) {
    const auto lhs_magnitude = magnitude(lhs_bits);
    const auto rhs_magnitude = magnitude(rhs_bits);
    if ((lhs_magnitude == 0 && rhs_magnitude == infinity_bits) ||
        (lhs_magnitude == infinity_bits && rhs_magnitude == 0)) {
        std::feraiseexcept(FE_INVALID);
        return std::bit_cast<float>(canonical_nan_bits);
    }

    const bool negate_product = type == IT::FNMSUB_S || type == IT::FNMADD_S;
    const bool subtract_addend = type == IT::FMSUB_S || type == IT::FNMADD_S;
    const float lhs = std::bit_cast<float>(lhs_bits);
    const float rhs = std::bit_cast<float>(rhs_bits);
    const float addend = std::bit_cast<float>(addend_bits);

    return std::fma(negate_product ? -lhs : lhs, rhs, subtract_addend ? -addend : addend);
}

}

FloatingResult execute_floating(InstructionType type, uint8_t rm,
                                uint32_t lhs, uint32_t rhs, uint32_t third) {
    switch (type) {
        case IT::FSGNJ_S:  return {magnitude(lhs) | (rhs & sign_mask)};
        case IT::FSGNJN_S: return {magnitude(lhs) | (~rhs & sign_mask)};
        case IT::FSGNJX_S: return {lhs ^ (rhs & sign_mask)};

        case IT::FMIN_S:
        case IT::FMAX_S:
            return minmax(type, lhs, rhs);

        case IT::FEQ_S:
        case IT::FLT_S:
        case IT::FLE_S:
            return compare(type, lhs, rhs);

        case IT::FCLASS_S:
            return {classify(lhs)};

        default:
            break;
    }

    const FloatEnvironment env(rm);
    const float a = std::bit_cast<float>(lhs);
    const float b = std::bit_cast<float>(rhs);
    float result;
    switch (type) {
        case IT::FADD_S:  result = a + b;        break;
        case IT::FSUB_S:  result = a - b;        break;
        case IT::FMUL_S:  result = a * b;        break;
        case IT::FDIV_S:  result = a / b;        break;
        case IT::FSQRT_S: result = std::sqrt(a); break;

        case IT::FMADD_S:
        case IT::FMSUB_S:
        case IT::FNMSUB_S:
        case IT::FNMADD_S:
            result = fused_multiply_add(type, lhs, rhs, third);
            break;

        case IT::FCVT_W_S:  return to_integer(lhs, true, env);
        case IT::FCVT_WU_S: return to_integer(lhs, false, env);
        case IT::FCVT_S_W:  result = static_cast<float>(std::bit_cast<int32_t>(lhs)); break;
        case IT::FCVT_S_WU: result = static_cast<float>(lhs);                         break;

        default:
            throw std::runtime_error("Invalid floating-point instruction");
    }

    const auto bits = std::bit_cast<uint32_t>(result);
    return {is_nan(bits) ? canonical_nan_bits : bits, env.flags()};
}

}

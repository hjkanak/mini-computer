#include "alu.hpp"

#include <limits>

#include "faults.hpp"

namespace {

constexpr uint32_t SIGN_BIT = 0x80000000u;

uint32_t bits(int32_t value) { return static_cast<uint32_t>(value); }

int32_t fromBits(uint32_t value) { return static_cast<int32_t>(value); }

void setResultFlags(uint32_t result, Flags& flags) {
    flags.zero = result == 0;
    flags.negative = (result & SIGN_BIT) != 0;
}

}  // namespace

int32_t addWithFlags(int32_t a, int32_t b, Flags& flags) {
    const uint32_t result = bits(a) + bits(b);
    setResultFlags(result, flags);
    flags.carry = result < bits(a);
    flags.overflow = ((bits(a) ^ result) & (bits(b) ^ result) & SIGN_BIT) != 0;
    return fromBits(result);
}

int32_t subtractWithFlags(int32_t a, int32_t b, Flags& flags) {
    const uint32_t result = bits(a) - bits(b);
    setResultFlags(result, flags);
    // carry means "no borrow", same convention as ARM, so CS/CC/HI/LS work
    flags.carry = bits(a) >= bits(b);
    flags.overflow = ((bits(a) ^ bits(b)) & (bits(a) ^ result) & SIGN_BIT) != 0;
    return fromBits(result);
}

int32_t wrapAdd(int32_t a, int32_t b) { return fromBits(bits(a) + bits(b)); }

int32_t wrapSubtract(int32_t a, int32_t b) { return fromBits(bits(a) - bits(b)); }

int32_t wrapMultiply(int32_t a, int32_t b) { return fromBits(bits(a) * bits(b)); }

int32_t divide(int32_t a, int32_t b) {
    if (b == 0) {
        throw CpuFault("division by zero");
    }
    if (a == std::numeric_limits<int32_t>::min() && b == -1) {
        return a;  // the real result does not fit in 32 bits
    }
    return a / b;
}

bool conditionHolds(Condition condition, const Flags& f) {
    switch (condition) {
        case COND_EQ: return f.zero;
        case COND_NE: return !f.zero;
        case COND_CS: return f.carry;
        case COND_CC: return !f.carry;
        case COND_MI: return f.negative;
        case COND_PL: return !f.negative;
        case COND_VS: return f.overflow;
        case COND_VC: return !f.overflow;
        case COND_HI: return f.carry && !f.zero;
        case COND_LS: return !f.carry || f.zero;
        case COND_GE: return f.negative == f.overflow;
        case COND_LT: return f.negative != f.overflow;
        case COND_GT: return !f.zero && f.negative == f.overflow;
        case COND_LE: return f.zero || f.negative != f.overflow;
        case COND_AL: return true;
    }
    return false;
}

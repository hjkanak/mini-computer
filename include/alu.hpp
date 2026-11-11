#ifndef ALU_HPP
#define ALU_HPP

#include <cstdint>

#include "isa.hpp"

struct Flags {
    bool zero = false;
    bool negative = false;
    bool carry = false;
    bool overflow = false;
};

// add and subtract also update the flags
int32_t addWithFlags(int32_t a, int32_t b, Flags& flags);
int32_t subtractWithFlags(int32_t a, int32_t b, Flags& flags);

// 32-bit arithmetic that wraps around and leaves the flags alone
int32_t wrapAdd(int32_t a, int32_t b);
int32_t wrapSubtract(int32_t a, int32_t b);
int32_t wrapMultiply(int32_t a, int32_t b);

// throws CpuFault when b is zero
int32_t divide(int32_t a, int32_t b);

bool conditionHolds(Condition condition, const Flags& flags);

#endif

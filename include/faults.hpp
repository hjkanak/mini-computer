#ifndef FAULTS_HPP
#define FAULTS_HPP

#include <stdexcept>

// bad address or no free frame
class MemoryFault : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// illegal instruction, division by zero
class CpuFault : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

#endif

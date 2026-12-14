#pragma once

#include <stdexcept>
#include <string>

namespace optimizer {

class OptimizerFailure : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class CounterFailure : public OptimizerFailure {
public:
    using OptimizerFailure::OptimizerFailure;
};

class PrivilegeFailure : public OptimizerFailure {
public:
    using OptimizerFailure::OptimizerFailure;
};

std::string adviceFor(const OptimizerFailure& failure);

}

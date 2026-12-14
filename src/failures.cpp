#include "failures.h"

namespace optimizer {

std::string adviceFor(const OptimizerFailure& failure) {
    if (dynamic_cast<const CounterFailure*>(&failure) != nullptr) {
        return "Windows could not read its memory counters. Run LODCTR /R as administrator, "
               "restart your PC, then try again.";
    }
    if (dynamic_cast<const PrivilegeFailure*>(&failure) != nullptr) {
        return "It needs administrator rights. Run the app as administrator, then try again.";
    }
    return "Windows refused the request. Restart your PC, then try again.";
}

}

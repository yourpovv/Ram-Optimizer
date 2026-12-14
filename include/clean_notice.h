#pragma once

#include "cleaning.h"
#include <string>

namespace optimizer {

struct CleanNotice {
    std::wstring title;
    std::wstring text;
};

CleanNotice cleanNotice(const CleanOutcome& outcome, CleanKind kind);

}

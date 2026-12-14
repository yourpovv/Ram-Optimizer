#include "terminal.h"
#include "support/test_case.h"

using test_support::expectEqual;

TEST("countTextWidth", "counts one column per plain letter") {
    expectEqual(optimizer::countTextWidth("Ram"), 3);
}

TEST("countTextWidth", "counts a multi-byte symbol as one column") {
    expectEqual(optimizer::countTextWidth("\xE2\x94\x80\xE2\x94\x80"), 2);
}

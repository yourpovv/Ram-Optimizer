#include "clean_notice.h"
#include "support/test_case.h"

using optimizer::bytesPerGigabyte;
using optimizer::CleanKind;
using optimizer::CleanNotice;
using test_support::expectEqual;

TEST("cleanNotice", "says how much memory came back") {
    const CleanNotice notice =
        optimizer::cleanNotice({1 * bytesPerGigabyte, 3 * bytesPerGigabyte}, CleanKind::freeUp);

    expectEqual(notice.title.find(L"2.0 GB") != std::wstring::npos, true);
}

TEST("cleanNotice", "does not claim a gain when memory use went up") {
    const CleanNotice notice =
        optimizer::cleanNotice({3 * bytesPerGigabyte, 2 * bytesPerGigabyte}, CleanKind::freeUp);

    expectEqual(notice.title.find(L"Freed") == std::wstring::npos, true);
}

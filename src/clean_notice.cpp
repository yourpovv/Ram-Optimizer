#include "clean_notice.h"
#include "tray_menu.h"

namespace optimizer {

CleanNotice cleanNotice(const CleanOutcome& outcome, CleanKind kind) {
    if (outcome.gainedBytes() < bytesPerMegabyte) {
        return {L"Nothing to free right now", L"Your apps need the memory they hold."};
    }
    const wchar_t* ending = kind == CleanKind::freeUp ? L" is available now." : L" is free now.";
    return {L"Freed " + shortBytes(outcome.gainedBytes()), shortBytes(outcome.bytesAfter) + ending};
}

}

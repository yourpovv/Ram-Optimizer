#include "memory_counters.h"
#include "windows_support.h"
#include <winperf.h>
#include <string>
#include <vector>

namespace optimizer {

namespace {

constexpr std::size_t initialReportBytes = 8192;

std::vector<BYTE> readMemoryReport() {
    const std::wstring objectNumber = std::to_wstring(memoryObject.number);
    std::vector<BYTE> report(initialReportBytes);
    for (;;) {
        DWORD byteCount = static_cast<DWORD>(report.size());
        const LSTATUS status = RegQueryValueExW(HKEY_PERFORMANCE_DATA, objectNumber.c_str(), nullptr, nullptr,
                                                report.data(), &byteCount);
        if (status == ERROR_SUCCESS) {
            report.resize(byteCount);
            return report;
        }
        if (status != ERROR_MORE_DATA) {
            throw CounterFailure(
                windowsErrorText("could not read memory details", static_cast<unsigned long>(status)));
        }
        report.resize(report.size() * 2);
    }
}

template <typename Structure>
const Structure& structureAt(const std::vector<BYTE>& report, std::size_t offset) {
    if (offset + sizeof(Structure) > report.size()) {
        throw CounterFailure("the Windows memory report ended early");
    }
    return *reinterpret_cast<const Structure*>(report.data() + offset);
}

class MemoryReport {
public:
    MemoryReport() : report_(readMemoryReport()) {
        objectOffset_ = structureAt<PERF_DATA_BLOCK>(report_, 0).HeaderLength;
        const auto& object = structureAt<PERF_OBJECT_TYPE>(report_, objectOffset_);
        if (object.ObjectNameTitleIndex != memoryObject.number) {
            throw CounterFailure("the Windows report has no memory section");
        }
        counterCount_ = object.NumCounters;
        definitionsOffset_ = objectOffset_ + object.HeaderLength;
        valuesOffset_ = objectOffset_ + object.DefinitionLength;
    }

    unsigned long long bytesOf(const CounterNumber& counter) const {
        std::size_t offset = definitionsOffset_;
        for (DWORD index = 0; index < counterCount_; ++index) {
            const auto& definition = structureAt<PERF_COUNTER_DEFINITION>(report_, offset);
            if (definition.CounterNameTitleIndex == counter.number) {
                return valueOf(definition);
            }
            offset += definition.ByteLength;
        }
        throw CounterFailure("Windows did not report counter " + std::to_string(counter.number));
    }

private:
    unsigned long long valueOf(const PERF_COUNTER_DEFINITION& definition) const {
        const std::size_t offset = valuesOffset_ + definition.CounterOffset;
        return definition.CounterSize == sizeof(ULONGLONG) ? structureAt<ULONGLONG>(report_, offset)
                                                           : structureAt<DWORD>(report_, offset);
    }

    std::vector<BYTE> report_;
    std::size_t objectOffset_ = 0;
    std::size_t definitionsOffset_ = 0;
    std::size_t valuesOffset_ = 0;
    DWORD counterCount_ = 0;
};

}

MemoryCounters readMemoryCounters() {
    const MemoryReport report;
    MemoryCounters counters;
    for (const CounterNumber& counter : standbyCounters) {
        counters.standbyBytes += report.bytesOf(counter);
    }
    counters.fileCacheBytes = report.bytesOf(fileCacheCounter);
    return counters;
}

}

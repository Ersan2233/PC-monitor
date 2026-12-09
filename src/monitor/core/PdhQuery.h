#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// PdhQuery.h - RAII wrapper around Windows PDH performance counters.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  PDH (performance counters) wrapper
 * ====================================================================== */
struct PdhItem {
    std::wstring name;
    double       value;
};

class PdhQuery {
public:
    PdhQuery() = default;
    PdhQuery(const PdhQuery&) = delete;
    PdhQuery& operator=(const PdhQuery&) = delete;
    ~PdhQuery() { close(); }

    bool open()
    {
        close();
        if (PdhOpenQueryW(nullptr, 0, &query_) != ERROR_SUCCESS) { query_ = nullptr; return false; }
        return true;
    }
    void close()
    {
        if (query_) { PdhCloseQuery(query_); query_ = nullptr; }
    }
    explicit operator bool() const { return query_ != nullptr; }

    bool add(const wchar_t* path, PDH_HCOUNTER& counter)
    {
        return query_ && PdhAddEnglishCounterW(query_, path, 0, &counter) == ERROR_SUCCESS;
    }
    bool collect() { return query_ && PdhCollectQueryData(query_) == ERROR_SUCCESS; }

    static bool value(PDH_HCOUNTER c, double& out)
    {
        PDH_FMT_COUNTERVALUE v;
        if (PdhGetFormattedCounterValue(c, PDH_FMT_DOUBLE, nullptr, &v) != ERROR_SUCCESS) return false;
        out = v.doubleValue;
        return true;
    }

    /* wildcard counters (e.g. "\Processor Information(*)\...") */
    static std::vector<PdhItem> items(PDH_HCOUNTER c)
    {
        std::vector<PdhItem> result;
        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, nullptr) !=
            static_cast<PDH_STATUS>(PDH_MORE_DATA))
            return result;
        std::vector<BYTE> buf(size);
        auto* it = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE, &size, &count, it) != ERROR_SUCCESS)
            return result;
        result.reserve(count);
        for (DWORD k = 0; k < count; ++k)
            result.push_back({ it[k].szName ? it[k].szName : L"", it[k].FmtValue.doubleValue });
        return result;
    }

private:
    PDH_HQUERY query_ = nullptr;
};

}  // namespace ct

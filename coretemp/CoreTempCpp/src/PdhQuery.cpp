#include "PdhQuery.h"
#include <pdhmsg.h>

namespace coretemp {

bool PdhQuery::open()
{
    close();
    if (PdhOpenQueryW(nullptr, 0, &query_) != ERROR_SUCCESS) { query_ = nullptr; return false; }
    return true;
}

void PdhQuery::close()
{
    if (query_) { PdhCloseQuery(query_); query_ = nullptr; }
}

bool PdhQuery::add(const wchar_t* path, PDH_HCOUNTER& counter)
{
    return query_ && PdhAddEnglishCounterW(query_, path, 0, &counter) == ERROR_SUCCESS;
}

bool PdhQuery::value(PDH_HCOUNTER c, double& out)
{
    PDH_FMT_COUNTERVALUE v;
    if (PdhGetFormattedCounterValue(c, PDH_FMT_DOUBLE, nullptr, &v) != ERROR_SUCCESS) return false;
    out = v.doubleValue;
    return true;
}

std::vector<PdhItem> PdhQuery::items(PDH_HCOUNTER c)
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

}  // namespace coretemp

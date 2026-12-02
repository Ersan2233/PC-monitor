#ifndef CORETEMP_PDHQUERY_H
#define CORETEMP_PDHQUERY_H

#include "Platform.h"
#include <pdh.h>
#include <string>
#include <vector>

namespace coretemp {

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

    bool open();
    void close();
    explicit operator bool() const { return query_ != nullptr; }

    bool add(const wchar_t* path, PDH_HCOUNTER& counter);
    bool collect() { return query_ && PdhCollectQueryData(query_) == ERROR_SUCCESS; }

    // Vereiste 43: 43. 2 useful (modern) call-by-references
    // double& out is een uitvoerparameter via referentie: de functie geeft succes of mislukken
    // terug als bool en levert de gemeten waarde via de referentie, zonder pointers (C-stijl
    // double* out) en zonder std::pair als returnwaarde.
    static bool value(PDH_HCOUNTER c, double& out);

    /* wildcard counters (e.g. "\Processor Information(*)\...") */
    static std::vector<PdhItem> items(PDH_HCOUNTER c);

private:
    PDH_HQUERY query_ = nullptr;
};

}  // namespace coretemp

#endif  // CORETEMP_PDHQUERY_H

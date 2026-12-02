// CsvLogger.h - writes every snapshot as one line of a CSV file
#ifndef CORETEMP_CSVLOGGER_H
#define CORETEMP_CSVLOGGER_H

#include "SensorSnapshot.h"

#include <fstream>
#include <string>

namespace coretemp {

class CsvLogger {
public:
    CsvLogger();
    ~CsvLogger();
    CsvLogger(const CsvLogger&) = delete;
    CsvLogger& operator=(const CsvLogger&) = delete;

    /* starts (or continues) logging to path. Throws std::runtime_error when the file cannot be opened. */
    void start(const std::wstring& path);
    void stop();
    bool active() const { return file_.is_open(); }
    const std::wstring& path() const { return path_; }

    void onSnapshot(const SensorSnapshot& snapshot);

private:
    std::ofstream file_;
    std::wstring  path_;
};

}  // namespace coretemp

#endif  // CORETEMP_CSVLOGGER_H

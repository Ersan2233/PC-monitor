#ifndef CORETEMP_PROCESSMANAGER_H
#define CORETEMP_PROCESSMANAGER_H

#include "Platform.h"
#include "WinUtil.h"
#include <string>
#include <vector>

namespace coretemp {

class ProcessInfo {
public:
    ProcessInfo();                                                        // default constructor
    ProcessInfo(DWORD pid, std::wstring name, DWORD threads, SIZE_T memory);  // parameterized constructor
    ProcessInfo(const ProcessInfo& other);                                // copy constructor
    ProcessInfo(ProcessInfo&& other) noexcept = default;
    ProcessInfo& operator=(const ProcessInfo& other) = default;
    ProcessInfo& operator=(ProcessInfo&& other) noexcept = default;

    DWORD pid() const { return pid_; }
    DWORD threads() const { return threads_; }
    SIZE_T memory() const { return memory_; }
    const std::wstring& name() const { return name_; }
    void setMemory(SIZE_T bytes) { memory_ = bytes; }

private:
    DWORD        pid_;
    DWORD        threads_;
    SIZE_T       memory_;
    std::wstring name_;
};

class ProcessManager {
public:
    /* the `count` processes that use the most memory */
    static std::vector<ProcessInfo> topByMemory(size_t count);

    static void terminate(DWORD pid);

    static void boost(DWORD pid);
};

}  // namespace coretemp

#endif  // CORETEMP_PROCESSMANAGER_H

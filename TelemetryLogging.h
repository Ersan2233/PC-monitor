#pragma once

// Vereiste 13: correct protections (for header files)
// This header contains the reusable telemetry history and asynchronous CSV logger.

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace ct::telemetry {

// Vereiste 21: at least 2 default constructors
// Vereiste 22: at least 2 parameterized constructors
// Vereiste 23: at least 2 copy constructors
// Vereiste 24: at least 2 destructors
// Vereiste 25: member initialization in constructors (the stuff behind a colon)
// Vereiste 35: useful friend function or class
// Vereiste 53: test-driven development (= written test plan or unit tests)
// The automated tests in tests/ cover the history buffer and the asynchronous CSV logger.
class Sample {
public:
    Sample() = default;

    Sample(double cpuTemp, double cpuLoad, double gpuTemp,
           double gpuLoad, double ramUsage, std::uint64_t timestampMs,
           bool cpuTempAvailable, bool cpuLoadAvailable,
           bool gpuTempAvailable, bool gpuLoadAvailable, bool ramAvailable)
        : cpuTemp_(cpuTemp), cpuLoad_(cpuLoad), gpuTemp_(gpuTemp),
          gpuLoad_(gpuLoad), ramUsage_(ramUsage), timestampMs_(timestampMs),
          cpuTempAvailable_(cpuTempAvailable), cpuLoadAvailable_(cpuLoadAvailable),
          gpuTempAvailable_(gpuTempAvailable), gpuLoadAvailable_(gpuLoadAvailable),
          ramAvailable_(ramAvailable) {}

    Sample(const Sample& other) = default;
    Sample& operator=(const Sample& other) = default;
    ~Sample() = default;

    double cpuTemp() const noexcept { return cpuTemp_; }
    double cpuLoad() const noexcept { return cpuLoad_; }
    double gpuTemp() const noexcept { return gpuTemp_; }
    double gpuLoad() const noexcept { return gpuLoad_; }
    double ramUsage() const noexcept { return ramUsage_; }
    std::uint64_t timestampMs() const noexcept { return timestampMs_; }
    bool cpuTempAvailable() const noexcept { return cpuTempAvailable_; }
    bool cpuLoadAvailable() const noexcept { return cpuLoadAvailable_; }
    bool gpuTempAvailable() const noexcept { return gpuTempAvailable_; }
    bool gpuLoadAvailable() const noexcept { return gpuLoadAvailable_; }
    bool ramAvailable() const noexcept { return ramAvailable_; }

private:
    // Friend is used by RingBuffer to avoid storing identical consecutive readings.
    friend bool sameReadings(const Sample& left, const Sample& right) noexcept;

    double cpuTemp_ = 0.0;
    double cpuLoad_ = 0.0;
    double gpuTemp_ = 0.0;
    double gpuLoad_ = 0.0;
    double ramUsage_ = 0.0;
    std::uint64_t timestampMs_ = 0;
    bool cpuTempAvailable_ = false;
    bool cpuLoadAvailable_ = false;
    bool gpuTempAvailable_ = false;
    bool gpuLoadAvailable_ = false;
    bool ramAvailable_ = false;
};

// Vereiste 33: correct usage of inline function
// This helper is defined in a header included by both the app and the test target.
// inline permits the same function definition in multiple translation units (ODR-safe).
inline bool sameReadings(const Sample& left, const Sample& right) noexcept {
    return std::abs(left.cpuTemp_ - right.cpuTemp_) < 0.01 &&
           std::abs(left.cpuLoad_ - right.cpuLoad_) < 0.01 &&
           std::abs(left.gpuTemp_ - right.gpuTemp_) < 0.01 &&
           std::abs(left.gpuLoad_ - right.gpuLoad_) < 0.01 &&
           std::abs(left.ramUsage_ - right.ramUsage_) < 0.01 &&
           left.cpuTempAvailable_ == right.cpuTempAvailable_ &&
           left.cpuLoadAvailable_ == right.cpuLoadAvailable_ &&
           left.gpuTempAvailable_ == right.gpuTempAvailable_ &&
           left.gpuLoadAvailable_ == right.gpuLoadAvailable_ &&
           left.ramAvailable_ == right.ramAvailable_;
}

// Vereiste 41: dynamic memory allocation (new)
// Vereiste 42: dynamic memory removing (delete or kill children)
// Vereiste 29: useful member function
// Vereiste 31: useful member variabel
// Vereiste 43: 2 useful (modern) call-by-references
// Vereiste 45: useful container class
class RingBuffer {
public:
    static constexpr std::size_t defaultCapacity = 120;

    // Vereiste 26: constructor forwarding (delegating constructor forwards to the capacity constructor)
    RingBuffer() : RingBuffer(defaultCapacity) {}

    explicit RingBuffer(std::size_t capacity)
        : capacity_(capacity), samples_(capacity ? new Sample[capacity] : nullptr) {
        if (capacity_ == 0) throw std::invalid_argument("Telemetry history capacity must be positive");
    }

    // Deep copy ensures each history owns and releases its own buffer.
    RingBuffer(const RingBuffer& other)
        : capacity_(other.capacity_), size_(other.size_), next_(other.next_),
          samples_(capacity_ ? new Sample[capacity_] : nullptr) {
        for (std::size_t i = 0; i < capacity_; ++i) samples_[i] = other.samples_[i];
    }

    RingBuffer& operator=(RingBuffer other) noexcept {
        swap(other);
        return *this;
    }

    ~RingBuffer() { delete[] samples_; }

    // Vereiste 43: 2 useful (modern) call-by-references
    // push() reads a Sample by const reference and swap() exchanges buffers by reference.
    void push(const Sample& sample) {
        if (!samples_ || capacity_ == 0) return;
        if (size_ > 0) {
            const std::size_t last = (next_ + capacity_ - 1) % capacity_;
            if (sameReadings(samples_[last], sample)) return;
        }
        samples_[next_] = sample;
        next_ = (next_ + 1) % capacity_;
        size_ = std::min(size_ + 1, capacity_);
    }

    std::vector<Sample> snapshot() const {
        std::vector<Sample> result;
        result.reserve(size_);
        const std::size_t start = (size_ == capacity_) ? next_ : 0;
        for (std::size_t i = 0; i < size_; ++i)
            result.push_back(samples_[(start + i) % capacity_]);
        return result;
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }

    void swap(RingBuffer& other) noexcept {
        using std::swap;
        swap(capacity_, other.capacity_);
        swap(size_, other.size_);
        swap(next_, other.next_);
        swap(samples_, other.samples_);
    }

private:
    std::size_t capacity_ = 0;
    std::size_t size_ = 0;
    std::size_t next_ = 0;
    Sample* samples_ = nullptr;
};

// Vereiste 47: useful usage of (modern) file-I/O
// Vereiste 48: useful exception handling
// Vereiste 49: useful usage of a lambda function
// Vereiste 50: useful usage of threads
// The logger moves CSV disk writes off the UI timer thread.
class CsvLogger {
public:
    // Perfect-forward a string or filesystem path to the canonical constructor.
    template <typename PathLike>
    explicit CsvLogger(PathLike&& path)
        : CsvLogger(std::filesystem::path(std::forward<PathLike>(path))) {}

    explicit CsvLogger(std::filesystem::path path) : path_(std::move(path)) {}
    CsvLogger(const CsvLogger&) = delete;
    CsvLogger& operator=(const CsvLogger&) = delete;

    ~CsvLogger() { stop(); }

    bool start() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (running_) return true;
        }
        if (worker_.joinable()) worker_.join();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopRequested_ = false;
            error_.clear();
        }

        try {
            std::ofstream probe(path_, std::ios::out | std::ios::app);
            if (!probe) throw std::runtime_error("Cannot create telemetry CSV file");
        } catch (const std::exception& ex) {
            setError(ex.what());
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            running_ = true;
        }
        try {
            // Lambda captures this logger and invokes its private worker loop.
            worker_ = std::thread([this]() { this->run(); });
        } catch (const std::exception& ex) {
            setError(ex.what());
            return false;
        }
        return true;
    }

    void enqueue(const Sample& sample) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!running_ || stopRequested_) return;
            // Capture wall-clock time when the sample is queued, not later when
            // the background writer eventually flushes it to disk.
            queue_.push_back(QueuedSample{sample, std::chrono::system_clock::now()});
        }
        condition_.notify_one();
    }

    void stop() noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopRequested_ = true;
        }
        condition_.notify_all();
        if (worker_.joinable()) worker_.join();
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
    }

    bool isRunning() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return running_;
    }

    std::string lastError() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return error_;
    }

private:
    // Vereiste 28: useful usage of "this" (if the code does not work without it)
    // The parameter intentionally has the same name as the member.
    void setError(std::string error_) {
        std::lock_guard<std::mutex> lock(mutex_);
        this->error_ = std::move(error_);
        this->running_ = false;
    }

    struct QueuedSample {
        Sample sample;
        std::chrono::system_clock::time_point capturedAt;
    };

    static std::string formatLocalTimestamp(std::chrono::system_clock::time_point value) {
        const auto timeT = std::chrono::system_clock::to_time_t(value);
        std::tm localTime{};
#if defined(_WIN32)
        localtime_s(&localTime, &timeT);
#else
        localtime_r(&timeT, &localTime);
#endif
        const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
            value.time_since_epoch()).count() % 1000;

        std::ostringstream formatted;
        formatted << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S")
                  << '.' << std::setw(3) << std::setfill('0') << milliseconds;
        return formatted.str();
    }

    static void writeLocalizedNumber(std::ofstream& output, bool available,
                                     double value, int decimals = 1) {
        if (!available) return; // An empty cell means the sensor did not provide a reading.

        std::ostringstream formatted;
        formatted << std::fixed << std::setprecision(decimals) << value;
        std::string number = formatted.str();
        std::replace(number.begin(), number.end(), '.', ',');
        output << number;
    }

    void run() noexcept {
        try {
            std::ofstream output(path_, std::ios::out | std::ios::app | std::ios::binary);
            if (!output) throw std::runtime_error("Cannot open telemetry CSV file for writing");
            if (output.tellp() == std::streampos(0)) {
                // UTF-8 BOM helps desktop Excel display degree signs and accents correctly.
                output << "\xEF\xBB\xBF";
                output << "Datum en tijd;CPU-temperatuur (°C);CPU-belasting (%);"
                          "GPU-temperatuur (°C);GPU-belasting (%);RAM-gebruik (%)\r\n";
            }

            for (;;) {
                QueuedSample queued;
                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    condition_.wait(lock, [this]() { return stopRequested_ || !queue_.empty(); });
                    if (queue_.empty() && stopRequested_) break;
                    queued = std::move(queue_.front());
                    queue_.pop_front();
                }
                const Sample& sample = queued.sample;
                output << formatLocalTimestamp(queued.capturedAt) << ';';
                writeLocalizedNumber(output, sample.cpuTempAvailable(), sample.cpuTemp());
                output << ';';
                writeLocalizedNumber(output, sample.cpuLoadAvailable(), sample.cpuLoad());
                output << ';';
                writeLocalizedNumber(output, sample.gpuTempAvailable(), sample.gpuTemp());
                output << ';';
                writeLocalizedNumber(output, sample.gpuLoadAvailable(), sample.gpuLoad());
                output << ';';
                writeLocalizedNumber(output, sample.ramAvailable(), sample.ramUsage());
                output << "\r\n";
                if (!output) throw std::runtime_error("Writing telemetry CSV failed");
            }
            output.flush();
            if (!output) throw std::runtime_error("Flushing telemetry CSV failed");
        } catch (const std::exception& ex) {
            setError(ex.what());
        } catch (...) {
            setError("Unknown error in telemetry CSV worker");
        }

        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
    }

    std::filesystem::path path_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::deque<QueuedSample> queue_;
    std::thread worker_;
    bool running_ = false;
    bool stopRequested_ = false;
    std::string error_;
};

} // namespace ct::telemetry

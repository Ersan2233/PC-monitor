#include "TelemetryLogging.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <regex>
#include <string>

using ct::telemetry::CsvLogger;
using ct::telemetry::RingBuffer;
using ct::telemetry::Sample;

namespace {
void require(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main()
{
    const Sample defaultSample;
    require(!defaultSample.cpuTempAvailable() && !defaultSample.gpuTempAvailable(),
            "default Sample should mark sensor values as unavailable");

    const Sample first(55.5, 25.0, 62.0, 40.0, 50.0, 1234,
                       true, true, true, true, true);
    const Sample same(55.5, 25.0, 62.0, 40.0, 50.0, 5678,
                      true, true, true, true, true);
    require(ct::telemetry::sameReadings(first, same),
            "sameReadings should ignore timestamp when sensor values match");
    const Sample unavailable(55.5, 25.0, 62.0, 40.0, 50.0, 5678,
                              false, true, true, true, true);
    require(!ct::telemetry::sameReadings(first, unavailable),
            "sensor availability changes should not be treated as duplicate readings");

    RingBuffer defaultHistory;
    require(defaultHistory.capacity() == RingBuffer::defaultCapacity,
            "default RingBuffer should use its documented capacity");

    RingBuffer history(3);
    history.push(first);
    history.push(same); // Same sensor values should not create a duplicate entry.
    require(history.size() == 1, "consecutive duplicate readings should be skipped");
    history.push(Sample(56.0, 26.0, 63.0, 41.0, 51.0, 2000,
                        true, true, true, true, true));
    history.push(Sample(57.0, 27.0, 64.0, 42.0, 52.0, 3000,
                        true, true, true, true, true));
    history.push(Sample(58.0, 28.0, 65.0, 43.0, 53.0, 4000,
                        true, true, true, true, true));
    require(history.size() == 3, "ring buffer should stay at its configured capacity");
    const auto wrappedSnapshot = history.snapshot();
    require(wrappedSnapshot.front().timestampMs() == 2000 &&
            wrappedSnapshot.back().timestampMs() == 4000,
            "ring buffer snapshot should return retained readings oldest-first after wraparound");

    RingBuffer copied(history);
    copied.push(Sample(59.0, 29.0, 66.0, 44.0, 54.0, 5000,
                       true, true, true, true, true));
    require(copied.size() == 3, "copied ring buffer should keep its own capacity");
    require(history.snapshot().back().timestampMs() == 4000,
            "deep-copied ring buffer must not modify the original buffer");

    RingBuffer assigned(1);
    assigned = history;
    require(assigned.capacity() == history.capacity() && assigned.size() == history.size(),
            "copy assignment should copy the buffer capacity and retained items");
    assigned.push(Sample(60.0, 30.0, 67.0, 45.0, 55.0, 6000,
                         true, true, true, true, true));
    require(history.snapshot().back().timestampMs() == 4000,
            "copy-assigned buffer should own independent storage");

    bool rejectedZeroCapacity = false;
    try {
        RingBuffer invalid(0);
    } catch (const std::invalid_argument&) {
        rejectedZeroCapacity = true;
    }
    require(rejectedZeroCapacity, "zero capacity should throw std::invalid_argument");

    const auto csvPath = std::filesystem::temp_directory_path() / "coretemp_telemetry_unit_test.csv";
    std::error_code ec;
    std::filesystem::remove(csvPath, ec);
    {
        CsvLogger logger(csvPath);
        require(logger.start(), "CSV logger should create/start its worker thread");
        require(logger.start(), "starting an already-running logger should be idempotent");
        logger.enqueue(first);
        // Missing sensor values must be written as empty CSV fields, not fabricated zeros.
        logger.enqueue(Sample(0, 0, 0, 0, 50.0, 5679,
                              false, false, false, false, true));
        logger.stop();
        require(!logger.isRunning(), "stop should join the CSV worker and clear the running state");
        require(logger.lastError().empty(), "CSV logger should finish without an I/O error");

        require(logger.start(), "CSV logger should be restartable after stop");
        logger.enqueue(Sample(58.0, 28.0, 65.0, 42.0, 53.0, 6789,
                              true, true, true, true, true));
        logger.stop();
        require(logger.lastError().empty(), "restarted CSV logger should finish without an I/O error");
    }

    std::ifstream input(csvPath);
    require(input.good(), "CSV output file should exist and be readable");
    const std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    const std::string header = "Datum en tijd;CPU-temperatuur (°C);CPU-belasting (%);"
                               "GPU-temperatuur (°C);GPU-belasting (%);RAM-gebruik (%)";
    require(contents.find(header) != std::string::npos,
            "CSV file should contain clear Dutch column headers with units");
    require(contents.find(";55,5;25,0;62,0;40,0;50,0") != std::string::npos,
            "CSV should use semicolon columns and decimal commas for Excel");
    require(contents.find(";;;;;50,0") != std::string::npos,
            "unavailable sensor fields should remain empty in CSV");
    require(contents.find(";58,0;28,0;65,0;42,0;53,0") != std::string::npos,
            "restarted logger should append new samples to the existing CSV");
    const std::regex localTimestampPattern(R"(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3};)");
    require(std::regex_search(contents, localTimestampPattern),
            "CSV sample rows should contain a readable local date/time with milliseconds");
    std::size_t headerCount = 0;
    for (std::size_t pos = 0; (pos = contents.find(header, pos)) != std::string::npos; pos += header.size())
        ++headerCount;
    require(headerCount == 1, "restarting the logger should not append a duplicate CSV header");
    require(contents.rfind("\xEF\xBB\xBF", 0) == 0,
            "CSV should begin with a UTF-8 BOM for Excel compatibility");
    input.close();
    std::filesystem::remove(csvPath, ec);

    const auto badDirectory = std::filesystem::temp_directory_path() / "coretemp_missing_parent_for_logger_test";
    std::filesystem::remove_all(badDirectory, ec);
    {
        CsvLogger invalidLogger(badDirectory / "cannot_create.csv");
        require(!invalidLogger.start(), "logger should reject a path whose parent directory does not exist");
        require(!invalidLogger.lastError().empty(), "logger should expose a useful file-open error");
    }

    std::cout << "All telemetry logging tests passed.\n";
    return EXIT_SUCCESS;
}

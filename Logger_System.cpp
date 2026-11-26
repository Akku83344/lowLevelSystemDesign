/*
===============================================================================
LLD PRACTICE: LOGGER SYSTEM
Purpose: SDE-1 Low-Level Design practice

PROBLEM
--------
Design an in-app logging library that writes messages to multiple destinations.
A client should be able to write logger.info("Server started") without
knowing how or where the message is stored.

REQUIREMENTS
------------
1. Support DEBUG, INFO, WARN, ERROR and FATAL levels.
2. Configure one minimum level; messages below it are ignored.
3. Support multiple destinations at the same time (console and file).
4. Every log entry contains a timestamp, level and message.
5. Support interchangeable formatting.
6. Make it easy to add another destination or formatter.
7. Provide one shared Logger instance.

CLASSES AND RESPONSIBILITIES
----------------------------
1. LogLevel
   Enum representing severity. Its numeric order is used for filtering.

2. LogMessage
   Holds the level, message and timestamp for one log entry.

3. Formatter
   Interface that converts a LogMessage into a string.

4. DefaultFormatter
   Produces: [timestamp] [LEVEL] message

5. LogAppender
   Base interface for a destination. It owns a Formatter.

6. ConsoleAppender
   Writes the formatted message to the console.

7. FileAppender
   Writes the formatted message to a file.

8. Logger
   Singleton that filters messages and sends accepted messages to every
   registered appender.

DESIGN PATTERNS
---------------
1. Singleton — Logger
   getInstance() returns the same shared Logger object.
   A function-local static is initialized thread-safely in C++11 and later.

2. Strategy — Formatter
   The appender uses the Formatter interface. We can change the formatting
   implementation without changing Logger or the destination.

IMPORTANT DESIGN DECISIONS
--------------------------
- Logger does not know the details of console or file output.
- Every appender receives every message that passes the minimum-level filter.
- unique_ptr expresses ownership: Logger owns its appenders, and each appender
  owns its formatter. Objects are cleaned up automatically.
- File rotation, asynchronous logging and remote logging are out of scope.

BUILD
-----
g++ -std=c++17 logger_system.cpp -o logger
./logger

===============================================================================
*/

#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

// -----------------------------------------------------------------------------
// 1. LogLevel
// -----------------------------------------------------------------------------

enum class LogLevel {
    DEBUG = 0,
    INFO,
    WARN,
    ERROR,
    FATAL
};

// -----------------------------------------------------------------------------
// 2. LogMessage
// -----------------------------------------------------------------------------

struct LogMessage {
    LogLevel level;
    std::string message;
    std::string timestamp;

    LogMessage(LogLevel logLevel, const std::string& text)
        : level(logLevel), message(text) {

        std::time_t now = std::time(nullptr);
        std::tm localTime = *std::localtime(&now);

        std::ostringstream output;
        output << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
        timestamp = output.str();
    }
};

// -----------------------------------------------------------------------------
// 3. Formatter interface
// -----------------------------------------------------------------------------

class Formatter {
public:
    virtual std::string format(const LogMessage& logMessage) const = 0;
    virtual ~Formatter() = default;
};

// -----------------------------------------------------------------------------
// 4. DefaultFormatter
// -----------------------------------------------------------------------------

class DefaultFormatter : public Formatter {
private:
    std::string levelToString(LogLevel level) const {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO:  return "INFO";
            case LogLevel::WARN:  return "WARN";
            case LogLevel::ERROR: return "ERROR";
            case LogLevel::FATAL: return "FATAL";
        }

        return "UNKNOWN";
    }

public:
    std::string format(const LogMessage& logMessage) const override {
        return "[" + logMessage.timestamp + "] [" +
               levelToString(logMessage.level) + "] " +
               logMessage.message;
    }
};

// -----------------------------------------------------------------------------
// 5. LogAppender interface
// -----------------------------------------------------------------------------

class LogAppender {
protected:
    std::unique_ptr<Formatter> formatter;

    explicit LogAppender(std::unique_ptr<Formatter> fmt)
        : formatter(std::move(fmt)) {}

    std::string formatMessage(const LogMessage& logMessage) const {
        return formatter->format(logMessage);
    }

public:
    virtual void write(const LogMessage& logMessage) = 0;
    virtual ~LogAppender() = default;
};

// -----------------------------------------------------------------------------
// 6. ConsoleAppender
// -----------------------------------------------------------------------------

class ConsoleAppender : public LogAppender {
public:
    explicit ConsoleAppender(std::unique_ptr<Formatter> fmt)
        : LogAppender(std::move(fmt)) {}

    void write(const LogMessage& logMessage) override {
        std::cout << formatMessage(logMessage) << '\n';
    }
};

// -----------------------------------------------------------------------------
// 7. FileAppender
// -----------------------------------------------------------------------------

class FileAppender : public LogAppender {
private:
    std::ofstream file;

public:
    FileAppender(const std::string& fileName,
                 std::unique_ptr<Formatter> fmt)
        : LogAppender(std::move(fmt)),
          file(fileName, std::ios::app) {

        if (!file.is_open()) {
            throw std::runtime_error("Could not open log file: " + fileName);
        }
    }

    void write(const LogMessage& logMessage) override {
        file << formatMessage(logMessage) << '\n';
        file.flush();
    }
};

// -----------------------------------------------------------------------------
// 8. Logger (Singleton)
// -----------------------------------------------------------------------------

class Logger {
private:
    LogLevel minLevel;
    std::vector<std::unique_ptr<LogAppender>> appenders;

    // Private constructor prevents creating Logger objects directly.
    Logger() : minLevel(LogLevel::DEBUG) {}

public:
    // Prevent copying: there should be only one Logger instance.
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    void setMinLevel(LogLevel level) {
        minLevel = level;
    }

    void addAppender(std::unique_ptr<LogAppender> appender) {
        appenders.push_back(std::move(appender));
    }

    void log(LogLevel level, const std::string& message) {
        // Enum values are ordered by severity.
        // Drop messages whose severity is below the configured minimum.
        if (static_cast<int>(level) < static_cast<int>(minLevel)) {
            return;
        }

        LogMessage logMessage(level, message);

        // Send the same log entry to every registered destination.
        for (const auto& appender : appenders) {
            appender->write(logMessage);
        }
    }

    // Convenient client-facing methods.
    void debug(const std::string& message) {
        log(LogLevel::DEBUG, message);
    }

    void info(const std::string& message) {
        log(LogLevel::INFO, message);
    }

    void warn(const std::string& message) {
        log(LogLevel::WARN, message);
    }

    void error(const std::string& message) {
        log(LogLevel::ERROR, message);
    }

    void fatal(const std::string& message) {
        log(LogLevel::FATAL, message);
    }
};

// -----------------------------------------------------------------------------
// 9. Demo
// -----------------------------------------------------------------------------

int main() {
    Logger& logger = Logger::getInstance();

    // Register two destinations. Each destination gets its own formatter.
    logger.addAppender(
        std::make_unique<ConsoleAppender>(
            std::make_unique<DefaultFormatter>()
        )
    );

    logger.addAppender(
        std::make_unique<FileAppender>(
            "application.log",
            std::make_unique<DefaultFormatter>()
        )
    );

    // Only INFO and more severe messages will be written.
    logger.setMinLevel(LogLevel::INFO);

    logger.debug("This debug message will be ignored.");
    logger.info("Server started successfully.");
    logger.warn("Disk space is running low.");
    logger.error("Database connection failed.");
    logger.fatal("Application is shutting down.");

    return 0;
}

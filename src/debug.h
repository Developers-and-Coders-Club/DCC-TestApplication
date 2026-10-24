#pragma once

/**
 * Blender-style Debugging Utilities for DCC Core
 * 
 * Provides:
 * - BLI_assert style assertions with file/line/function info
 * - Debug logging with categories and levels (only in debug builds)
 * - Compile-time configuration via CMake options
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <stdexcept>
#include <string>
#include <string_view>
#include <chrono>
#include <source_location> // C++20, fallback for C++17

namespace dcc {
namespace debug {

// ============================================================================
// Configuration - Controlled via CMake options
// ============================================================================

// Enable/disable assertions (default: enabled in Debug/RelWithDebInfo)
#ifndef DCC_ENABLE_ASSERTS
#  if defined(NDEBUG)
#    define DCC_ENABLE_ASSERTS 0
#  else
#    define DCC_ENABLE_ASSERTS 1
#  endif
#endif

// Enable/disable debug logging (default: enabled in Debug only)
#ifndef DCC_ENABLE_DEBUG_LOG
#  if defined(NDEBUG)
#    define DCC_ENABLE_DEBUG_LOG 0
#  else
#    define DCC_ENABLE_DEBUG_LOG 1
#  endif
#endif

// Abort on assertion failure (default: true for debug, false for release-with-debug)
#ifndef DCC_ASSERT_ABORT
#  if defined(NDEBUG)
#    define DCC_ASSERT_ABORT 0
#  else
#    define DCC_ASSERT_ABORT 1
#  endif
#endif

// Log assertions even when not aborting
#ifndef DCC_ASSERT_LOG
#  define DCC_ASSERT_LOG 1
#endif

// ============================================================================
// Source Location Helper (C++17 compatible)
// ============================================================================

struct SourceLocation {
    const char* file_name;
    const char* function_name;
    uint32_t line;
    uint32_t column;

    static constexpr SourceLocation current(
        const char* file = __builtin_FILE(),
        const char* func = __builtin_FUNCTION(),
        uint32_t line = __builtin_LINE(),
        uint32_t col = 0  // Not available in C++17
    ) noexcept {
        return {file, func, line, col};
    }

    // Get short file name (without path)
    const char* short_file() const noexcept {
        const char* slash = std::strrchr(file_name, '/');
        const char* backslash = std::strrchr(file_name, '\\');
        const char* last = slash > backslash ? slash : backslash;
        return last ? last + 1 : file_name;
    }
};

// ============================================================================
// Assertion Handling
// ============================================================================

enum class AssertBehavior {
    Abort,      // Call std::abort()
    Break,      // Trigger debugger break (SIGTRAP/__debugbreak)
    Continue,   // Just log and continue
    Throw       // Throw std::runtime_error (for testing)
};

inline void assertion_failed(
    const char* expr,
    const char* msg,
    const SourceLocation& loc,
    AssertBehavior behavior = AssertBehavior::Abort
) {
    // Format: [ASSERT] file:line (function): expression failed: message
    std::fprintf(stderr,
        "\n\033[1;31m[ASSERT FAILED]\033[0m %s:%u (%s)\n"
        "  Expression: %s\n"
        "  Message: %s\n",
        loc.short_file(), loc.line, loc.function_name,
        expr, msg ? msg : "(no message)"
    );
    std::fflush(stderr);

    switch (behavior) {
        case AssertBehavior::Abort:
            std::abort();
        case AssertBehavior::Break:
#  if defined(_MSC_VER)
            __debugbreak();
#  else
            __builtin_trap();
#  endif
            std::abort(); // Fallback if trap doesn't stop
        case AssertBehavior::Continue:
            return; // Log and continue
        case AssertBehavior::Throw:
            throw std::runtime_error(
                std::string("Assertion failed: ") + expr + 
                " at " + loc.short_file() + ":" + std::to_string(loc.line)
            );
    }
    std::abort(); // Should never reach for Abort/Break
}

// ============================================================================
// BLI_assert Style Macros
// ============================================================================

#if DCC_ENABLE_ASSERTS

// Basic assertion: DCC_assert(expr)
// Like Blender's BLI_assert - aborts on failure in debug
#  define DCC_assert(expr) \
    do { \
        if (!(expr)) { \
            ::dcc::debug::assertion_failed(#expr, nullptr, \
                ::dcc::debug::SourceLocation::current(), \
                ::dcc::debug::AssertBehavior::Abort); \
        } \
    } while (0)

// Assertion with message: DCC_assert_msg(expr, msg)
#  define DCC_assert_msg(expr, msg) \
    do { \
        if (!(expr)) { \
            ::dcc::debug::assertion_failed(#expr, msg, \
                ::dcc::debug::SourceLocation::current(), \
                ::dcc::debug::AssertBehavior::Abort); \
        } \
    } while (0)

// Assertion that logs but continues: DCC_assert_continue(expr)
#  define DCC_assert_continue(expr) \
    do { \
        if (!(expr)) { \
            ::dcc::debug::assertion_failed(#expr, "assertion failed (continuing)", \
                ::dcc::debug::SourceLocation::current(), \
                ::dcc::debug::AssertBehavior::Continue); \
        } \
    } while (0)

// Assertion for unreachable code: DCC_assert_unreachable()
// Like Blender's BLI_assert_unreachable()
#  define DCC_assert_unreachable() \
    do { \
        ::dcc::debug::assertion_failed("unreachable", "code should not be reached", \
            ::dcc::debug::SourceLocation::current(), \
            ::dcc::debug::AssertBehavior::Abort); \
    } while (0)

// Assertion for unreachable with message
#  define DCC_assert_unreachable_msg(msg) \
    do { \
        ::dcc::debug::assertion_failed("unreachable", msg, \
            ::dcc::debug::SourceLocation::current(), \
            ::dcc::debug::AssertBehavior::Abort); \
    } while (0)

#else // DCC_ENABLE_ASSERTS == 0

// No-op in release builds (but keep expression evaluation for side effects)
#  define DCC_assert(expr) \
    do { (void)(expr); } while (0)
#  define DCC_assert_msg(expr, msg) \
    do { (void)(expr); } while (0)
#  define DCC_assert_continue(expr) \
    do { (void)(expr); } while (0)
#  define DCC_assert_unreachable() \
    do { } while (0)
#  define DCC_assert_unreachable_msg(msg) \
    do { } while (0)

#endif // DCC_ENABLE_ASSERTS

// ============================================================================
// Debug Logging System
// ============================================================================

enum class LogLevel : uint8_t {
    Trace = 0,
    Debug = 1,
    Info  = 2,
    Warn  = 3,
    Error = 4,
    Fatal = 5
};

enum class LogCategory : uint8_t {
    General = 0,
    Parser  = 1,
    Network = 2,
    Crypto  = 3,
    Collator = 4,
    Python  = 5,  // pybind11 boundary
    Memory  = 6
};

// Global log level filter (can be changed at runtime)
inline LogLevel g_log_level = LogLevel::Debug;
inline LogCategory g_log_category_mask = static_cast<LogCategory>(0xFF); // All categories

// Check if logging is enabled for level/category
inline bool should_log(LogLevel level, LogCategory category) noexcept {
#if DCC_ENABLE_DEBUG_LOG
    return static_cast<uint8_t>(level) >= static_cast<uint8_t>(g_log_level) &&
           (static_cast<uint8_t>(g_log_category_mask) & static_cast<uint8_t>(category));
#else
    return false;
#endif
}

// Color codes for terminal output
inline const char* level_color(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace: return "\033[36m";  // Cyan
        case LogLevel::Debug: return "\033[32m";  // Green
        case LogLevel::Info:  return "\033[34m";  // Blue
        case LogLevel::Warn:  return "\033[33m";  // Yellow
        case LogLevel::Error: return "\033[31m";  // Red
        case LogLevel::Fatal: return "\033[1;31m"; // Bold Red
    }
    return "\033[0m";
}

inline const char* level_name(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace: return "TRACE";
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Fatal: return "FATAL";
    }
    return "?????";
}

inline const char* category_name(LogCategory cat) noexcept {
    switch (cat) {
        case LogCategory::General:  return "GEN";
        case LogCategory::Parser:   return "PAR";
        case LogCategory::Network:  return "NET";
        case LogCategory::Crypto:   return "CRY";
        case LogCategory::Collator: return "COL";
        case LogCategory::Python:   return "PY ";
        case LogCategory::Memory:   return "MEM";
    }
    return "???";
}

// Core logging function
inline void log_message(
    LogLevel level,
    LogCategory category,
    const SourceLocation& loc,
    const char* format,
    ...
) noexcept {
    if (!should_log(level, category)) return;

    // Print prefix: [LEVEL CAT] file:line (func):
    std::fprintf(stderr, "%s[%s %s]\033[0m %s:%u (%s): ",
        level_color(level), level_name(level), category_name(category),
        loc.short_file(), loc.line, loc.function_name);

    // Print formatted message
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);

    std::fputc('\n', stderr);
    std::fflush(stderr);
}

// ============================================================================
// Logging Macros
// ============================================================================

#if DCC_ENABLE_DEBUG_LOG

// DCC_LOG(category, level, format, ...)
// Example: DCC_LOG(Parser, Debug, "Parsing question %s", q.id.c_str())
#  define DCC_LOG(category, level, format, ...) \
    do { \
        if (::dcc::debug::should_log(::dcc::debug::LogLevel::level, ::dcc::debug::LogCategory::category)) { \
            ::dcc::debug::log_message(::dcc::debug::LogLevel::level, \
                ::dcc::debug::LogCategory::category, \
                ::dcc::debug::SourceLocation::current(), \
                format, ##__VA_ARGS__); \
        } \
    } while (0)

// Convenience macros for each level
#  define DCC_TRACE(category, format, ...) DCC_LOG(category, Trace, format, ##__VA_ARGS__)
#  define DCC_DEBUG(category, format, ...) DCC_LOG(category, Debug, format, ##__VA_ARGS__)
#  define DCC_INFO(category, format, ...)  DCC_LOG(category, Info,  format, ##__VA_ARGS__)
#  define DCC_WARN(category, format, ...)  DCC_LOG(category, Warn,  format, ##__VA_ARGS__)
#  define DCC_ERROR(category, format, ...) DCC_LOG(category, Error, format, ##__VA_ARGS__)
#  define DCC_FATAL(category, format, ...) DCC_LOG(category, Fatal, format, ##__VA_ARGS__)

// Category-specific macros for brevity
#  define DCC_LOG_PARSER(level, format, ...)  DCC_LOG(Parser, level, format, ##__VA_ARGS__)
#  define DCC_LOG_NETWORK(level, format, ...) DCC_LOG(Network, level, format, ##__VA_ARGS__)
#  define DCC_LOG_CRYPTO(level, format, ...)  DCC_LOG(Crypto, level, format, ##__VA_ARGS__)
#  define DCC_LOG_COLLATOR(level, format, ...) DCC_LOG(Collator, level, format, ##__VA_ARGS__)
#  define DCC_LOG_PYTHON(level, format, ...)  DCC_LOG(Python, level, format, ##__VA_ARGS__)
#  define DCC_LOG_MEMORY(level, format, ...)  DCC_LOG(Memory, level, format, ##__VA_ARGS__)
#  define DCC_LOG_GENERAL(level, format, ...) DCC_LOG(General, level, format, ##__VA_ARGS__)

#else // DCC_ENABLE_DEBUG_LOG == 0

#  define DCC_LOG(category, level, format, ...) do { } while (0)
#  define DCC_TRACE(category, format, ...) do { } while (0)
#  define DCC_DEBUG(category, format, ...) do { } while (0)
#  define DCC_INFO(category, format, ...)  do { } while (0)
#  define DCC_WARN(category, format, ...)  do { } while (0)
#  define DCC_ERROR(category, format, ...) do { } while (0)
#  define DCC_FATAL(category, format, ...) do { } while (0)
#  define DCC_LOG_PARSER(level, format, ...) do { } while (0)
#  define DCC_LOG_NETWORK(level, format, ...) do { } while (0)
#  define DCC_LOG_CRYPTO(level, format, ...) do { } while (0)
#  define DCC_LOG_COLLATOR(level, format, ...) do { } while (0)
#  define DCC_LOG_PYTHON(level, format, ...) do { } while (0)
#  define DCC_LOG_MEMORY(level, format, ...) do { } while (0)
#  define DCC_LOG_GENERAL(level, format, ...) do { } while (0)

#endif // DCC_ENABLE_DEBUG_LOG

// ============================================================================
// Runtime Configuration Functions
// ============================================================================

// Set global log level at runtime
inline void set_log_level(LogLevel level) noexcept {
    g_log_level = level;
}

// Set category mask at runtime (bitwise OR of LogCategory values)
inline void set_log_categories(uint8_t mask) noexcept {
    g_log_category_mask = static_cast<LogCategory>(mask);
}

// Enable specific category
inline void enable_log_category(LogCategory cat) noexcept {
    g_log_category_mask = static_cast<LogCategory>(
        static_cast<uint8_t>(g_log_category_mask) | static_cast<uint8_t>(cat)
    );
}

// Disable specific category
inline void disable_log_category(LogCategory cat) noexcept {
    g_log_category_mask = static_cast<LogCategory>(
        static_cast<uint8_t>(g_log_category_mask) & ~static_cast<uint8_t>(cat)
    );
}

// ============================================================================
// Scoped Timer for Performance Debugging
// ============================================================================

class ScopedTimer {
public:
    ScopedTimer(const char* name, LogCategory cat = LogCategory::General, LogLevel lvl = LogLevel::Debug)
        : name_(name), category_(cat), level_(lvl) {
        start_ = std::chrono::high_resolution_clock::now();
    }

    ~ScopedTimer() {
        if (!should_log(level_, category_)) return;
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start_).count();
        log_message(level_, category_, SourceLocation::current(),
            "%s took %ld µs (%.3f ms)", name_, duration, duration / 1000.0);
    }

private:
    const char* name_;
    LogCategory category_;
    LogLevel level_;
    std::chrono::high_resolution_clock::time_point start_;
};

// Macro for easy scoped timing
#  define DCC_SCOPED_TIMER(name) \
    ::dcc::debug::ScopedTimer DCC_CONCAT(_timer_, __LINE__)(name)
#  define DCC_SCOPED_TIMER_CAT(name, cat, level) \
    ::dcc::debug::ScopedTimer DCC_CONCAT(_timer_, __LINE__)(name, ::dcc::debug::LogCategory::cat, ::dcc::debug::LogLevel::level)

#  define DCC_CONCAT_IMPL(a, b) a##b
#  define DCC_CONCAT(a, b) DCC_CONCAT_IMPL(a, b)

} // namespace debug
} // namespace dcc

// ============================================================================
// Short aliases for convenience (can be disabled via DCC_NO_SHORT_MACROS)
// ============================================================================

#ifndef DCC_NO_SHORT_MACROS
#  define dcc_assert           ::dcc::debug::DCC_assert
#  define dcc_assert_msg       ::dcc::debug::DCC_assert_msg
#  define dcc_assert_continue  ::dcc::debug::DCC_assert_continue
#  define dcc_unreachable      ::dcc::debug::DCC_assert_unreachable
#  define dcc_unreachable_msg  ::dcc::debug::DCC_assert_unreachable_msg
#  define dcc_log              ::dcc::debug::DCC_LOG
#  define dcc_trace            ::dcc::debug::DCC_TRACE
#  define dcc_debug            ::dcc::debug::DCC_DEBUG
#  define dcc_info             ::dcc::debug::DCC_INFO
#  define dcc_warn             ::dcc::debug::DCC_WARN
#  define dcc_error            ::dcc::debug::DCC_ERROR
#  define dcc_fatal            ::dcc::debug::DCC_FATAL
#  define dcc_scoped_timer     ::dcc::debug::DCC_SCOPED_TIMER
#endif
/**
 * Debug System Test
 * 
 * Tests the DCC debug macros and logging system.
 * Run with: ./build/tests/test_debug
 */

#include "debug.h"
#include <iostream>
#include <vector>
#include <string>

// Test function to verify assertions work
void test_assertions() {
    std::cout << "\n=== Testing Assertions ===\n";
    
    // This should pass
    int x = 42;
    DCC_assert(x == 42);
    DCC_DEBUG(General, "Basic assertion passed");
    
    // This would fail (commented out to allow test to run)
    // DCC_assert(x == 0); // Would trigger assertion failure
    
    // Test continue assertion
    DCC_assert_continue(x > 100); // This will log but continue
    DCC_DEBUG(General, "Continue assertion logged (x=42, expected >100)");
    
    // Test unreachable
    // DCC_assert_unreachable(); // Would trigger unreachable
    
    std::cout << "Assertion tests completed\n";
}

// Test function to verify debug logging
void test_logging() {
    std::cout << "\n=== Testing Debug Logging ===\n";
    
    // Set log level to Trace to see everything
    dcc::debug::set_log_level(dcc::debug::LogLevel::Trace);
    
    // Test all log levels
    DCC_TRACE(General, "This is a TRACE message");
    DCC_DEBUG(General, "This is a DEBUG message with value: %d", 42);
    DCC_INFO(General, "This is an INFO message");
    DCC_WARN(General, "This is a WARNING message");
    DCC_ERROR(General, "This is an ERROR message");
    DCC_FATAL(General, "This is a FATAL message");
    
    // Test category-specific logging
    DCC_LOG_PARSER(Debug, "Parser debug message");
    DCC_LOG_NETWORK(Info, "Network info message");
    DCC_LOG_CRYPTO(Warn, "Crypto warning");
    DCC_LOG_COLLATOR(Error, "Collator error");
    
    // Test scoped timer
    {
        DCC_SCOPED_TIMER("Test operation");
        // Simulate some work
        volatile int sum = 0;
        for (int i = 0; i < 100000; ++i) sum += i;
    }
    
    // Test category-specific timer
    {
        DCC_SCOPED_TIMER_CAT("Parser operation", Parser, Info);
        volatile int sum = 0;
        for (int i = 0; i < 50000; ++i) sum += i;
    }
    
    std::cout << "Logging tests completed\n";
}

// Test function for runtime log control
void test_runtime_log_control() {
    std::cout << "\n=== Testing Runtime Log Control ===\n";
    
    // Disable all logging
    dcc::debug::set_log_level(dcc::debug::LogLevel::Fatal);
    DCC_DEBUG(General, "This should NOT appear (level=Fatal)");
    DCC_INFO(General, "This should NOT appear");
    
    // Re-enable debug
    dcc::debug::set_log_level(dcc::debug::LogLevel::Debug);
    DCC_DEBUG(General, "This SHOULD appear (level=Debug)");
    
    // Disable specific category
    dcc::debug::disable_log_category(dcc::debug::LogCategory::Parser);
    DCC_DEBUG(Parser, "This should NOT appear (Parser disabled)");
    DCC_DEBUG(Network, "This SHOULD appear (Network enabled)");
    
    // Re-enable
    dcc::debug::enable_log_category(dcc::debug::LogCategory::Parser);
    DCC_DEBUG(Parser, "This SHOULD appear again (Parser re-enabled)");
    
    std::cout << "Runtime log control tests completed\n";
}

// Test function for source location
void test_source_location() {
    std::cout << "\n=== Testing Source Location ===\n";
    
    auto loc = dcc::debug::SourceLocation::current();
    std::cout << "File: " << loc.file_name << "\n";
    std::cout << "Function: " << loc.function_name << "\n";
    std::cout << "Line: " << loc.line << "\n";
    std::cout << "Short file: " << loc.short_file() << "\n";
    
    std::cout << "Source location tests completed\n";
}

int main() {
    std::cout << "DCC Debug System Test\n";
    std::cout << "=====================\n";
    
    test_source_location();
    test_assertions();
    test_logging();
    test_runtime_log_control();
    
    std::cout << "\n=== All tests passed! ===\n";
    return 0;
}
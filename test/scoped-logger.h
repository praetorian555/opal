#pragma once

#include "opal/logging.h"

/**
 * Makes a logger the global one for the length of a scope, and puts the default logger back after it. Given no logger it uses
 * one of its own that writes nowhere, for a test of code that logs, so that what it logs stays out of the test output.
 *
 * Kept out of test-helpers.h, which every test precompiles: with opal/logging.h in that header, Apple clang 17.0.0 corrupts its
 * own heap and aborts while compiling json-value-test.cpp at -O2.
 */
struct ScopedLogger
{
    ScopedLogger() { Opal::SetLogger(&m_logger); }
    explicit ScopedLogger(Opal::Logger* logger) { Opal::SetLogger(logger); }
    ~ScopedLogger() { Opal::SetLogger(nullptr); }

    ScopedLogger(const ScopedLogger&) = delete;
    ScopedLogger& operator=(const ScopedLogger&) = delete;

private:
    Opal::Logger m_logger;
};

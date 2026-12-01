#pragma once
#include <atomic>
#include <chrono>
#include <string>

#include "store.h"

// Simple counters for the /api/stats endpoint.
extern std::atomic<unsigned long long> g_commands;
extern std::atomic<int> g_clients;
extern const std::chrono::steady_clock::time_point g_start;

// Runs one command line. Returns the reply text (ends with '\n', or empty
// for a blank line). Sets quit = true on QUIT/EXIT.
std::string execute(Store& store, const std::string& line,
                    const std::string& dbFile, bool& quit);
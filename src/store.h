#pragma once
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Thread-safe: every public method takes mu_.
class Store {
public:
    struct KeyInfo {
        std::string key;
        std::string value;
        long long ttl;  // seconds, -1 = no expiry
    };

    void set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    bool del(const std::string& key);
    bool exists(const std::string& key);
    bool expire(const std::string& key, long long seconds);
    long long ttl(const std::string& key);  // -2 = missing, -1 = no expiry
    std::vector<std::string> keys();
    std::vector<KeyInfo> snapshot();  // all live keys with value + TTL
    void clear();
    bool save(const std::string& path);
    bool load(const std::string& path);

private:
    using Clock = std::chrono::steady_clock;

    struct Entry {
        std::string value;
        std::optional<Clock::time_point> expiresAt;
    };

    // Caller must already hold mu_. Returns nullptr if missing or expired.
    Entry* find(const std::string& key);

    std::mutex mu_;
    std::unordered_map<std::string, Entry> data_;
};
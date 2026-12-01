#include "store.h"

#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>
#include <iomanip>

Store::Entry* Store::find(const std::string& key) {
    auto it = data_.find(key);
    if (it == data_.end()) return nullptr;
    if (it->second.expiresAt && Clock::now() >= *it->second.expiresAt) {
        data_.erase(it);  // lazy expiry
        return nullptr;
    }
    return &it->second;
}

void Store::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mu_);
    data_[key] = Entry{value, std::nullopt};
}

std::optional<std::string> Store::get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    Entry* e = find(key);
    if (!e) return std::nullopt;
    return e->value;
}

bool Store::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!find(key)) return false;
    data_.erase(key);
    return true;
}

bool Store::exists(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    return find(key) != nullptr;
}

bool Store::expire(const std::string& key, long long seconds) {
    std::lock_guard<std::mutex> lock(mu_);
    Entry* e = find(key);
    if (!e) return false;
    e->expiresAt = Clock::now() + std::chrono::seconds(seconds);
    return true;
}

long long Store::ttl(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    Entry* e = find(key);
    if (!e) return -2;
    if (!e->expiresAt) return -1;
    auto left = std::chrono::duration_cast<std::chrono::seconds>(
        *e->expiresAt - Clock::now());
    return left.count();
}

std::vector<std::string> Store::keys() {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<std::string> out;
    for (auto it = data_.begin(); it != data_.end();) {
        if (it->second.expiresAt && Clock::now() >= *it->second.expiresAt) {
            it = data_.erase(it);
        } else {
            out.push_back(it->first);
            ++it;
        }
    }
    return out;
}

std::vector<Store::KeyInfo> Store::snapshot() {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<KeyInfo> out;
    const auto now = Clock::now();
    for (auto it = data_.begin(); it != data_.end();) {
        if (it->second.expiresAt && now >= *it->second.expiresAt) {
            it = data_.erase(it);
            continue;
        }
        long long ttl = -1;
        if (it->second.expiresAt) {
            ttl = std::chrono::duration_cast<std::chrono::seconds>(
                      *it->second.expiresAt - now).count();
        }
        out.push_back(KeyInfo{it->first, it->second.value, ttl});
        ++it;
    }
    return out;
}

void Store::clear() {
    std::lock_guard<std::mutex> lock(mu_);
    data_.clear();
}

// File format, one entry per line: key value expiryUnixSeconds (-1 = none)
bool Store::save(const std::string& path) {
    std::lock_guard<std::mutex> lock(mu_);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out) return false;

        for (auto it = data_.begin(); it != data_.end();) {
            if (it->second.expiresAt && Clock::now() >= *it->second.expiresAt) {
                it = data_.erase(it);
                continue;
            }
            long long exp = -1;
            if (it->second.expiresAt) {
                auto remaining = *it->second.expiresAt - Clock::now();
                auto wall = std::chrono::system_clock::now() + remaining;
                exp = std::chrono::duration_cast<std::chrono::seconds>(
                          wall.time_since_epoch()).count();
            }
                        out << std::quoted(it->first) << ' ' << std::quoted(it->second.value)
                << ' ' << exp << '\n';
        }
        out.flush();
        if (!out) return false;
    }

    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool Store::load(const std::string& path) {
    std::lock_guard<std::mutex> lock(mu_);
    std::ifstream in(path);
    if (!in) return false;

    data_.clear();
    const auto nowWall = std::chrono::system_clock::now();
    std::string key, value;
    long long exp;

    while (in >> std::quoted(key) >> std::quoted(value) >> exp) {
        Entry e{value, std::nullopt};
        if (exp != -1) {
            std::chrono::system_clock::time_point wall{std::chrono::seconds(exp)};
            if (wall <= nowWall) continue;
            e.expiresAt = Clock::now() +
                std::chrono::duration_cast<Clock::duration>(wall - nowWall);
        }
        data_[key] = std::move(e);
    }
    return true;
}
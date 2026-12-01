#include "commands.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>
#include <vector>

std::atomic<unsigned long long> g_commands{0};
std::atomic<int> g_clients{0};
const std::chrono::steady_clock::time_point g_start = std::chrono::steady_clock::now();

// Splits on whitespace; "double quotes" group words. Inside quotes,
// \" gives a quote, \\ a backslash, \n a newline. "" is an empty value.
// Returns false on an unterminated quote.
static bool tokenize(const std::string& line, std::vector<std::string>& out) {
    size_t i = 0;
    const size_t n = line.size();
    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= n) break;

        std::string tok;
        bool inQuote = false;
        while (i < n && (inQuote || !std::isspace(static_cast<unsigned char>(line[i])))) {
            char c = line[i++];
            if (c == '"') {
                inQuote = !inQuote;
            } else if (inQuote && c == '\\' && i < n) {
                char e = line[i++];
                tok += (e == 'n') ? '\n' : e;
            } else {
                tok += c;
            }
        }
        if (inQuote) return false;
        out.push_back(std::move(tok));
    }
    return true;
}

static std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

std::string execute(Store& store, const std::string& line,
                    const std::string& dbFile, bool& quit) {
    std::vector<std::string> args;
    if (!tokenize(line, args)) return "ERR unbalanced quotes\n";
    if (args.empty()) return "";
    ++g_commands;

    const std::string cmd = upper(args[0]);
    std::ostringstream out;

    if (cmd == "QUIT" || cmd == "EXIT") {
        quit = true;
        out << "OK\n";
    } else if (cmd == "SET" && args.size() == 3) {
        store.set(args[1], args[2]);
        out << "OK\n";
    } else if (cmd == "GET" && args.size() == 2) {
        auto v = store.get(args[1]);
        out << (v ? *v : "(nil)") << "\n";
    } else if (cmd == "DEL" && args.size() == 2) {
        out << "(integer) " << store.del(args[1]) << "\n";
    } else if (cmd == "EXISTS" && args.size() == 2) {
        out << "(integer) " << store.exists(args[1]) << "\n";
    } else if (cmd == "EXPIRE" && args.size() == 3) {
        try {
            out << "(integer) " << store.expire(args[1], std::stoll(args[2])) << "\n";
        } catch (const std::exception&) {
            out << "ERR value is not an integer\n";
        }
    } else if (cmd == "TTL" && args.size() == 2) {
        out << "(integer) " << store.ttl(args[1]) << "\n";
    } else if (cmd == "KEYS" && args.size() == 1) {
        auto ks = store.keys();
        if (ks.empty()) out << "(empty)\n";
        for (const auto& k : ks) out << k << "\n";
    } else if (cmd == "FLUSHALL" && args.size() == 1) {
        store.clear();
        out << "OK\n";
    } else if (cmd == "SAVE" && args.size() == 1) {
        out << (store.save(dbFile) ? "OK\n" : "ERR save failed\n");
    } else {
        out << "ERR unknown command or wrong arguments\n";
    }
    return out.str();
}
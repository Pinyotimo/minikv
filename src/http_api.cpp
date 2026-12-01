#include "http_api.h"

#include <httplib.h>

#include <chrono>
#include <cstdio>
#include <iostream>

#include "commands.h"

static std::string jsonEscape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    o += buf;
                } else {
                    o += static_cast<char>(c);
                }
        }
    }
    return o;
}

void runHttpApi(Store& store, const std::string& dbFile, unsigned short port) {
    httplib::Server svr;
    svr.set_payload_max_length(4096);

    // Only the Vite dev server may call this from a browser.
    svr.set_default_headers({
        {"Access-Control-Allow-Origin", "http://localhost:5173"},
        {"Access-Control-Allow-Methods", "GET, POST, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"},
    });
    svr.Options(R"(/api/.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
    });

    svr.Get("/api/keys", [&](const httplib::Request&, httplib::Response& res) {
        auto items = store.snapshot();
        std::string j = "[";
        for (size_t i = 0; i < items.size(); ++i) {
            if (i) j += ',';
            j += "{\"key\":\"" + jsonEscape(items[i].key) +
                 "\",\"value\":\"" + jsonEscape(items[i].value) +
                 "\",\"ttl\":" + std::to_string(items[i].ttl) + "}";
        }
        j += "]";
        res.set_content(j, "application/json");
    });

    svr.Get("/api/stats", [&](const httplib::Request&, httplib::Response& res) {
        auto up = std::chrono::duration_cast<std::chrono::seconds>(
                      std::chrono::steady_clock::now() - g_start).count();
        std::string j = "{\"keys\":" + std::to_string(store.snapshot().size()) +
                        ",\"commands\":" + std::to_string(g_commands.load()) +
                        ",\"clients\":" + std::to_string(g_clients.load()) +
                        ",\"uptimeSeconds\":" + std::to_string(up) + "}";
        res.set_content(j, "application/json");
    });

    // Body = one raw command line, e.g. "SET a 1".
    svr.Post("/api/command", [&](const httplib::Request& req, httplib::Response& res) {
        bool quit = false;
        std::string reply = execute(store, req.body, dbFile, quit);
        res.set_content("{\"reply\":\"" + jsonEscape(reply) + "\"}", "application/json");
    });

    std::cout << "minikv HTTP API on http://127.0.0.1:" << port << "\n";
    if (!svr.listen("127.0.0.1", port)) {
        std::cerr << "HTTP listen failed (port " << port << " in use?)\n";
    }
}
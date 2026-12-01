#include <asio.hpp>
#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

#include "commands.h"
#include "http_api.h"
#include "store.h"

using asio::ip::tcp;

static const std::string kDbFile = "minikv.db";

// One thread runs this per connected client.
static void session(tcp::socket sock, Store& store, const std::string& db) {
    ++g_clients;
    try {
        asio::streambuf buf(4096);  // cap line length
        bool quit = false;
        while (!quit) {
            asio::read_until(sock, buf, '\n');  // throws on disconnect
            std::istream is(&buf);
            std::string line;
            std::getline(is, line);
            if (!line.empty() && line.back() == '\r') line.pop_back();

            std::string reply = execute(store, line, db, quit);
            if (!reply.empty()) asio::write(sock, asio::buffer(reply));
        }
    } catch (const std::exception&) {
        // client left or sent too much; just end this session
    }
    --g_clients;
}

int main(int argc, char** argv) {
    const unsigned short tcpPort =
        argc > 1 ? static_cast<unsigned short>(std::stoi(argv[1])) : 6380;
    const unsigned short httpPort =
        argc > 2 ? static_cast<unsigned short>(std::stoi(argv[2])) : 8787;

    Store store;
    store.load(kDbFile);

    // Autosave every 30 seconds. save() takes the Store mutex, so it is
    // safe alongside client threads.
    std::thread([&store] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(30));
            store.save(kDbFile);
        }
    }).detach();

    std::thread(runHttpApi, std::ref(store), std::cref(kDbFile), httpPort).detach();

    try {
        asio::io_context io;
        tcp::acceptor acceptor(
            io, tcp::endpoint(asio::ip::make_address("127.0.0.1"), tcpPort));
        std::cout << "minikv TCP server on 127.0.0.1:" << tcpPort << "\n";

        for (;;) {
            tcp::socket sock(io);
            acceptor.accept(sock);
            std::thread(session, std::move(sock), std::ref(store),
                        std::cref(kDbFile)).detach();
        }
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 1;
    }
}
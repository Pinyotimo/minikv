#include <iostream>
#include <string>

#include "commands.h"
#include "store.h"

static const std::string kDbFile = "minikv.db";

int main() {
    Store store;
    store.load(kDbFile);

        std::thread([&store] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(30));
            store.save(kDbFile);
        }
    }).detach();

    std::string line;
    bool quit = false;
    std::cout << "minikv> " << std::flush;
    while (!quit && std::getline(std::cin, line)) {
        std::cout << execute(store, line, kDbFile, quit);
        if (!quit) std::cout << "minikv> " << std::flush;
    }
    store.save(kDbFile);
    return 0;
}
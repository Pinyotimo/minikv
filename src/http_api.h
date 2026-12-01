#pragma once
#include <string>

#include "store.h"

// Blocks forever. Serves the REST API on 127.0.0.1:port.
void runHttpApi(Store& store, const std::string& dbFile, unsigned short port);
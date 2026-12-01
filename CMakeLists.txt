cmake_minimum_required(VERSION 3.16)
project(minikv CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)

include(FetchContent)
FetchContent_Declare(asio
  GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
  GIT_TAG asio-1-30-2
  GIT_SHALLOW TRUE)
FetchContent_Declare(httplib
  GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
  GIT_TAG v0.18.3
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(asio httplib)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra)
endif()

add_library(minikv_core STATIC src/store.cpp src/commands.cpp)
target_include_directories(minikv_core PUBLIC src)

add_executable(minikv src/main.cpp)
target_link_libraries(minikv PRIVATE minikv_core)

find_package(Threads REQUIRED)
add_executable(minikv_server src/server.cpp src/http_api.cpp)
target_include_directories(minikv_server SYSTEM PRIVATE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(minikv_server PRIVATE ASIO_STANDALONE)
target_link_libraries(minikv_server PRIVATE minikv_core httplib::httplib Threads::Threads)
if(WIN32)
  target_compile_definitions(minikv_server PRIVATE _WIN32_WINNT=0x0A00)
  target_link_libraries(minikv_server PRIVATE ws2_32 mswsock)
endif()
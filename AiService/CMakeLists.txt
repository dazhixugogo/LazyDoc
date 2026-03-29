cmake_minimum_required(VERSION 3.10)
project(AiService)

set(CMAKE_CXX_STANDARD 17)

# 查找 Boost, Curl, PkgConfig
find_package(Boost REQUIRED COMPONENTS system)
find_package(CURL REQUIRED)
find_package(PkgConfig REQUIRED)

# 查找 nlohmann_json
pkg_check_modules(JSON REQUIRED nlohmann_json)

add_executable(AiService main.cpp)

target_link_libraries(AiService PRIVATE 
    Boost::system
    CURL::libcurl
    pthread
)

target_include_directories(AiService PRIVATE ${JSON_INCLUDE_DIRS})
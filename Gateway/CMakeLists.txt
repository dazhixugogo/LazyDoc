cmake_minimum_required(VERSION 3.10)
project(Gateway)

set(CMAKE_CXX_STANDARD 17)

# 自动寻找 Boost
find_package(Boost REQUIRED COMPONENTS system)

add_executable(Gateway main.cpp)

# 链接线程库和 Boost
target_link_libraries(Gateway PRIVATE 
    Boost::system
    pthread
)
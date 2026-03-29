cmake_minimum_required(VERSION 3.10)
project(AuthService)

set(CMAKE_CXX_STANDARD 17)

# 1. 查找 Boost
find_package(Boost REQUIRED COMPONENTS system)
# 2. 查找 MySQL/MariaDB
find_package(PkgConfig REQUIRED)
pkg_check_modules(MARIADB REQUIRED mariadb)

add_executable(AuthService main.cpp)

# 3. 链接所有库
target_link_libraries(AuthService PRIVATE 
    Boost::system
    ${MARIADB_LIBRARIES}
    pthread
)

# 4. 包含头文件路径
target_include_directories(AuthService PRIVATE ${MARIADB_INCLUDE_DIRS})
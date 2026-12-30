cmake_minimum_required(VERSION 3.16)
project(backend-cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Debug 模式带 ASan（对齐 Makefile 的 memcheck 习惯）
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

add_compile_options(-Wall -Wextra)

# ---------- 依赖：Drogon（HTTP/WS/事件循环） ----------
find_package(Drogon CONFIG REQUIRED)

# ---------- 依赖：MySQL C API（沿用 demo 的 mysqlclient） ----------
find_path(MYSQL_INCLUDE_DIR mysql/mysql.h
    PATHS /usr/include /usr/local/include /usr/include/x86_64-linux-gnu)
find_library(MYSQL_LIB mysqlclient
    PATHS /usr/lib/x86_64-linux-gnu /usr/local/lib)
if(NOT MYSQL_INCLUDE_DIR OR NOT MYSQL_LIB)
    message(FATAL_ERROR "未找到 mysqlclient，请先: apt install libmysql-dev")
endif()

# ---------- 可执行目标 ----------
add_executable(sonic-native
    src/main.cpp
    src/ConnectionPool.cpp
    src/DBUtil.cpp
    src/controller/HealthController.cpp
    src/filter/JwtAuthFilter.cpp
)

target_include_directories(sonic-native PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${MYSQL_INCLUDE_DIR}
)

target_link_libraries(sonic-native PRIVATE
    Drogon::Drogon
    ${MYSQL_LIB}
    pthread
)

# ---------- 静态检查 / 内存检查（对齐你 demo 的 Makefile target） ----------
find_program(CPPCHECK_EXE cppcheck)
if(CPPCHECK_EXE)
    add_custom_target(analyze
        COMMAND ${CPPCHECK_EXE} --enable=all --suppress=missingIncludeSystem -I${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "cppcheck 静态检查")
endif()

find_program(VALGRIND_EXE valgrind)
if(VALGRIND_EXE)
    add_custom_target(memcheck
        COMMAND ${VALGRIND_EXE} --leak-check=full $<TARGET_FILE:sonic-native>
        DEPENDS sonic-native
        COMMENT "valgrind 内存检查")
endif()

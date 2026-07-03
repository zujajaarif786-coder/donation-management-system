cmake_minimum_required(VERSION 3.16)
project(DonationManagementSystem CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Dependency: Python 3 (embedding, via Python.h)
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter Development REQUIRED)

# ---------------------------------------------------------------------------
# Dependency: MySQL Connector/C++ (mysqlcppconn)
# There is no official upstream CMake config on every platform, so we search
# manually. Override MYSQLCPPCONN_ROOT if it's installed in a custom path,
# e.g.: cmake -B build -DMYSQLCPPCONN_ROOT=/opt/mysql-connector-cpp
# ---------------------------------------------------------------------------
find_path(MYSQLCPPCONN_INCLUDE_DIR
    NAMES cppconn/driver.h
    PATHS ${MYSQLCPPCONN_ROOT}/include /usr/include /usr/local/include
)

find_library(MYSQLCPPCONN_LIBRARY
    NAMES mysqlcppconn mysqlcppconn8
    PATHS ${MYSQLCPPCONN_ROOT}/lib /usr/lib /usr/local/lib /usr/lib/x86_64-linux-gnu
)

if (NOT MYSQLCPPCONN_INCLUDE_DIR OR NOT MYSQLCPPCONN_LIBRARY)
    message(FATAL_ERROR
        "MySQL Connector/C++ not found. Install it (see README) or pass "
        "-DMYSQLCPPCONN_ROOT=/path/to/mysql-connector-cpp")
endif()

# ---------------------------------------------------------------------------
# Dependency: nlohmann/json (header-only). Installed system-wide via package
# manager, or vendored under third_party/json/single_include - see README.
# ---------------------------------------------------------------------------
find_package(nlohmann_json QUIET)

# ---------------------------------------------------------------------------
# Target
# ---------------------------------------------------------------------------
add_executable(donation_management_system
    src/main.cpp
    src/Donor.cpp
    src/DatabaseManager.cpp
    src/AnalyticsEngine.cpp
)

target_include_directories(donation_management_system PRIVATE
    include
    ${MYSQLCPPCONN_INCLUDE_DIR}
    ${Python3_INCLUDE_DIRS}
)

target_link_libraries(donation_management_system PRIVATE
    ${MYSQLCPPCONN_LIBRARY}
    Python3::Python
)

if (nlohmann_json_FOUND)
    target_link_libraries(donation_management_system PRIVATE nlohmann_json::nlohmann_json)
else()
    # Fall back to a vendored single header if the package isn't installed system-wide.
    target_include_directories(donation_management_system PRIVATE third_party/json/single_include)
endif()

target_compile_options(donation_management_system PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -O2>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2>
)

# Copy schema.sql and the python/ directory next to the built binary for convenience.
add_custom_command(TARGET donation_management_system POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/python $<TARGET_FILE_DIR:donation_management_system>/../python
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_SOURCE_DIR}/schema.sql $<TARGET_FILE_DIR:donation_management_system>/../schema.sql
)

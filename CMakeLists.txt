cmake_minimum_required(VERSION 3.16)
project(virex LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "build type" FORCE)
endif()

# glob instead of manual lists, so new files just get picked up, no more
# forgetting to register something in here by hand
file(GLOB_RECURSE VIREX_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c
)
list(REMOVE_ITEM VIREX_CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)
# main.cpp is globbed with everything else, so it has to be removed or the library grows a second entry point
add_library(virex_core STATIC ${VIREX_CORE_SOURCES})

target_include_directories(virex_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(virex_core PUBLIC Threads::Threads)
target_compile_options(virex_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(virex src/main.cpp)
target_link_libraries(virex PRIVATE virex_core)
target_compile_options(virex PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    file(GLOB_RECURSE VIREX_TEST_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp
    )
    # tests are globbed separately so adding a new file never means editing this list
    add_executable(virex_tests ${VIREX_TEST_SOURCES})
    target_link_libraries(virex_tests PRIVATE virex_core)
    target_include_directories(virex_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )
    target_compile_options(virex_tests PRIVATE -Wall -Wextra -Wpedantic)
    # the golden test reads examples and digests relative to the source tree,
    # not the build directory it happens to be launched from
    target_compile_definitions(virex_tests PRIVATE
        VIREX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME virex_tests COMMAND virex_tests)
    if(UNIX)
        find_program(BASH_EXECUTABLE bash REQUIRED)
        add_test(NAME virex_bind_smoke
            COMMAND ${BASH_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/bind/smoke.sh
                $<TARGET_FILE:virex>
                ${CMAKE_CURRENT_SOURCE_DIR}/src
                ${CMAKE_CXX_COMPILER})
        set_tests_properties(virex_bind_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        add_test(NAME virex_fmt_smoke
            COMMAND ${BASH_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/fmt/smoke.sh
                $<TARGET_FILE:virex>)
        set_tests_properties(virex_fmt_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        add_test(NAME virex_site_smoke
            COMMAND ${BASH_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/site/smoke.sh
                ${CMAKE_CURRENT_SOURCE_DIR})
        set_tests_properties(virex_site_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        add_test(NAME virex_site_playground_smoke
            COMMAND ${BASH_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/site/playground_smoke.sh
                ${CMAKE_CURRENT_SOURCE_DIR}
                $<TARGET_FILE:virex>)
        set_tests_properties(virex_site_playground_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        add_test(NAME virex_site_playground_browser_smoke
            COMMAND ${BASH_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/site/playground_browser_smoke.sh
                ${CMAKE_CURRENT_SOURCE_DIR})
        set_tests_properties(virex_site_playground_browser_smoke PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        add_test(NAME virex_pkg_check
            COMMAND $<TARGET_FILE:virex> pkg check --root ${CMAKE_CURRENT_SOURCE_DIR})
        set_tests_properties(virex_pkg_check PROPERTIES
            PASS_REGULAR_EXPRESSION "103 module\\(s\\) checked, 0 bad")
        foreach(module strings lists maps sorting numbers sets result queues heap deque graph cache matrix option interval url tree string_builder unionfind ring search template statemachine diff decimal ipaddr ini cli logging dag rational complex roman humanize phonetic combinatorics grid texttable stack priorityqueue trie bitfield polynomial sequence bloom markdown expression textwrap shellquote suffixarray cron xmlp jsonpatch orderedmap primes graphviz rate pagination bigint html querystring money bitstream properties lcs fuzzy jsonpointer yaml astar percent calendar crc32 invertedindex textstats canonicaljson bencode adler32 morse ngram pagerank segmenttree testing ranges paths time text pairs stats validation encoding bits json semver crypto units geo color csv toml uuid duration regex glob)
            add_test(NAME virex_stdlib_${module}
                COMMAND ${BASH_EXECUTABLE}
                    ${CMAKE_CURRENT_SOURCE_DIR}/stdlib/${module}/tests/run.sh
                    $<TARGET_FILE:virex>
                    ${CMAKE_CURRENT_SOURCE_DIR})
            set_tests_properties(virex_stdlib_${module} PROPERTIES
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        endforeach()
    endif()
endif()

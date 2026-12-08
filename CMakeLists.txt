cmake_minimum_required(VERSION 3.20)
project(rv_simulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)

option(SANITIZE "Enable compiler sanitizers" OFF)
option(BUILD_TESTS "Build unit tests" ON)

if (MSVC)
    add_compile_options(/W4 /WX /Od /d1noelide)
else()
    add_compile_options(
        -Wall
        -Wextra
        -Werror
        $<$<BOOL:${SANITIZE}>:-fsanitize=address,undefined>
    )
    add_link_options(
        $<$<BOOL:${SANITIZE}>:-fsanitize=address,undefined>
    )
endif()

add_executable(${PROJECT_NAME}  
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/instruction_impl.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/floating_point.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/inc)

add_subdirectory(snippy-plugin)
set(floating_point_targets ${PROJECT_NAME})
if (${BUILD_TESTS})
    add_subdirectory(tests)
    list(APPEND floating_point_targets UnitTesting)
endif()

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/floating_point.cpp
    TARGET_DIRECTORY ${floating_point_targets}
    PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/fp:strict,-frounding-math>"
)

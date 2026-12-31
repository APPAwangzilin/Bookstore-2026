cmake_minimum_required(VERSION 3.16)
project(Bookstore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_executable(code
    src/main.cpp
)

target_include_directories(code PRIVATE src)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(code PRIVATE
        -O1 -g -Wall -Wextra -Wshadow -Wconversion
        -fsanitize=address,undefined
    )
    target_link_options(code PRIVATE
        -fsanitize=address,undefined
    )
else()
    target_compile_options(code PRIVATE
        -Ofast
        -march=native
        -mtune=native
        -funroll-loops
        -fomit-frame-pointer
        -fno-exceptions
        -fno-rtti
        -DNDEBUG
    )

    # GCC 专属激进优化
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(code PRIVATE
            -fipa-pta
            -fno-semantic-interposition
        )
    endif()

    # 链接期优化（LTO）
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ipo_ok)
    if(ipo_ok)
        set_property(TARGET code PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()
endif()
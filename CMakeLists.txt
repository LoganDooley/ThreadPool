cmake_minimum_required(VERSION 3.10)
project(ThreadPool VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ThreadPool INTERFACE)
add_library(ThreadPool::ThreadPool ALIAS ThreadPool)

target_include_directories(ThreadPool INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(ThreadPool INTERFACE cxx_std_23)

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    add_executable(ThreadPoolTest tests/main.cpp)
    target_link_libraries(ThreadPoolTest PRIVATE ThreadPool)
endif()

include(GNUInstallDirs)

install(TARGETS ThreadPool
    EXPORT ThreadPoolTargets
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(DIRECTORY include/ 
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT ThreadPoolTargets
    FILE ThreadPoolTargets.cmake
    NAMESPACE ThreadPool::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ThreadPool
)
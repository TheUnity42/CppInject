cmake_minimum_required(VERSION 3.27)
project(CppInject LANGUAGES C CXX VERSION 0.1.0)

# configure the header library
add_library(CppInject INTERFACE)
target_include_directories(CppInject INTERFACE include)

add_executable(CppInjectTest test/main.cpp)
target_link_libraries(CppInjectTest PRIVATE CppInject)

# configure the library installation
include(GNUInstallDirs)
install(TARGETS CppInject
        EXPORT CppInjectTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION include)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# install(EXPORT CppInjectTargets
#         FILE CppInjectTargets.cmake
#         NAMESPACE CppInject::
#         DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CppInject)
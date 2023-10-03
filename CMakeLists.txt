cmake_minimum_required (VERSION 3.13)
project (CPP-UTILS VERSION 1.0.0 LANGUAGES CXX C)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_definitions(_USE_MATH_DEFINES)

# Setup the windows .m2 install location
if(WIN32)
	message("Identified windows enviroment. Moving install location to .m2")
	message("User profile .m2 install directory \"$ENV{USERPROFILE}/.m2/cmake\"")
	file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.m2/cmake" CMAKE_PREFIX_PATH)
	file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.m2/cmake" CMAKE_INSTALL_PREFIX)
	file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.m2/cmake/include" M2_INCLUDE_PATH)
	include_directories("${M2_INCLUDE_PATH}")
endif()

# external deps
find_package(Threads)

# CPP Utils Library
add_library(AxientCppUtils INTERFACE)
# add include directories for the standalone logger
target_include_directories(AxientCppUtils
                           INTERFACE
							$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                            $<INSTALL_INTERFACE:include/axient/CppUtils>
                           )
# install the library
install(TARGETS AxientCppUtils
		EXPORT AxientCppUtilsTarget
		DESTINATION "lib")
# install the headers
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/" DESTINATION "include/axient/CppUtils/")
# install the cmake config
install(EXPORT AxientCppUtilsTarget
		DESTINATION lib/cmake/AxientCppUtils)

# install the configuration
include(CMakePackageConfigHelpers)
configure_package_config_file(${CMAKE_CURRENT_SOURCE_DIR}/AxientCppUtilsConfig.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/AxientCppUtilsConfig.cmake"
	INSTALL_DESTINATION lib/cmake/AxientCppUtils
	NO_SET_AND_CHECK_MACRO
	NO_CHECK_REQUIRED_COMPONENTS_MACRO
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/AxientCppUtilsConfigVersion.cmake"
  VERSION "${JNIUtils_VERSION_MAJOR}.${JNIUtils_VERSION_MINOR}.${JNIUtils_VERSION_PATCH}"
  COMPATIBILITY AnyNewerVersion
)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/AxientCppUtilsConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/AxientCppUtilsConfigVersion.cmake
  DESTINATION lib/cmake/AxientCppUtils
)
export(EXPORT AxientCppUtilsTarget
  FILE "${CMAKE_CURRENT_BINARY_DIR}/AxientCppUtilsTargets.cmake"
)
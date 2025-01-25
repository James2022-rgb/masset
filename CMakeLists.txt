cmake_minimum_required(VERSION 3.22)

#
# Internal variables
#

set(TARGET_NAME "masset")
set(SRC_DIR "src")

#
# Project
#

project(${TARGET_NAME}
  VERSION 0.1.0.0
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED True)
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror=thread-safety")
endif()

add_library(${TARGET_NAME} STATIC)
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_23)

if(MSVC)
  target_compile_options(${TARGET_NAME} PRIVATE /W4)
else()
  target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -Werror)
endif()

set(SOURCES_PRIVATE
  ${SRC_DIR}/masset/private/masset.cpp
)
source_group("Private" FILES ${SOURCES_PRIVATE})

set(HEADERS_PUBLIC
  ${SRC_DIR}/masset/public/masset.h
)
source_group("Public" FILES ${HEADERS_PUBLIC})

#
#
#

set(SOURCES
  ${SOURCES_PRIVATE}
)

set(HEADERS
  ${HEADERS_PUBLIC}
)

target_sources(${TARGET_NAME} PRIVATE ${SOURCES})
target_sources(${TARGET_NAME} PRIVATE ${HEADERS})

target_include_directories(${TARGET_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${SRC_DIR}/masset/private
)
target_include_directories(${TARGET_NAME} PUBLIC
  ${SRC_DIR}
)

target_link_libraries(${TARGET_NAME} PUBLIC
  mbase
)

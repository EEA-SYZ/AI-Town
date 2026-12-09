cmake_minimum_required(VERSION 3.20)

project(AITown LANGUAGES CXX)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_COMPILER "gcc")
set(CMAKE_CXX_COMPILER "g++")

###################################################################################
file(GLOB_RECURSE SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB_RECURSE LIB CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lib/*.dll")
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/curl-8.22.0_1-win64-mingw/include/
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/dotenv-cpp/
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/nlohmann/
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/ggml/
    ${CMAKE_CURRENT_SOURCE_DIR}/ind/llama/
    )
###################################################################################
    
add_executable(main ${SRC})
target_link_libraries(main ${LIB})
set_target_properties(main PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin/")
file(COPY ${LIB} DESTINATION "${CMAKE_CURRENT_SOURCE_DIR}/bin/")

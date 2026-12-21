cmake_minimum_required(VERSION 3.16)
project(DSPLabConsumerExample LANGUAGES CXX)
find_package(DSPLab 1.2 CONFIG REQUIRED)
add_executable(cpp-words cpp_words.cpp)
target_link_libraries(cpp-words PRIVATE DSPLab::analysis)

add_executable(cpp-runtime cpp_runtime.cpp)
target_link_libraries(cpp-runtime PRIVATE DSPLab::runtime)

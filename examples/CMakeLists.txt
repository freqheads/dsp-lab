cmake_minimum_required(VERSION 3.16)
project(DSPLabConsumerExample LANGUAGES CXX)
find_package(DSPLab 1.2 CONFIG REQUIRED)
add_executable(cpp-prepared-fft cpp_prepared_fft.cpp)
target_link_libraries(cpp-prepared-fft PRIVATE DSPLab::runtime)
add_executable(cpp-lpc cpp_lpc.cpp)
target_link_libraries(cpp-lpc PRIVATE DSPLab::runtime)
add_executable(cpp-resampling cpp_resampling.cpp)
target_link_libraries(cpp-resampling PRIVATE DSPLab::runtime)
add_executable(cpp-words cpp_words.cpp)
target_link_libraries(cpp-words PRIVATE DSPLab::analysis)

add_executable(cpp-runtime cpp_runtime.cpp)
target_link_libraries(cpp-runtime PRIVATE DSPLab::runtime)

add_executable(cpp-ui-plotter cpp_ui_plotter.cpp)
target_link_libraries(cpp-ui-plotter PRIVATE DSPLab::analysis)

add_executable(cpp-ui-spectrum cpp_ui_spectrum.cpp)
target_link_libraries(cpp-ui-spectrum PRIVATE DSPLab::analysis)

add_executable(cpp-ui-scalar-widgets cpp_ui_scalar_widgets.cpp)
target_link_libraries(cpp-ui-scalar-widgets PRIVATE DSPLab::analysis)

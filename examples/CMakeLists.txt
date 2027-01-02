cmake_minimum_required(VERSION 3.16)
project(DSPLabConsumerExample LANGUAGES CXX)
find_package(DSPLab 1.2 CONFIG REQUIRED)
add_executable(cpp-prepared-fft cpp_prepared_fft.cpp)
target_link_libraries(cpp-prepared-fft PRIVATE DSPLab::runtime)
add_executable(cpp-lpc cpp_lpc.cpp)
target_link_libraries(cpp-lpc PRIVATE DSPLab::runtime)
add_executable(cpp-burg-lpc cpp_burg_lpc.cpp)
target_link_libraries(cpp-burg-lpc PRIVATE DSPLab::runtime)
add_executable(cpp-lpc-conditioning cpp_lpc_conditioning.cpp)
target_link_libraries(cpp-lpc-conditioning PRIVATE DSPLab::runtime)
add_executable(cpp-spline cpp_spline.cpp)
target_link_libraries(cpp-spline PRIVATE DSPLab::runtime)
add_executable(cpp-resampling cpp_resampling.cpp)
target_link_libraries(cpp-resampling PRIVATE DSPLab::runtime)
add_executable(cpp-words cpp_words.cpp)
target_link_libraries(cpp-words PRIVATE DSPLab::analysis)

add_executable(cpp-runtime cpp_runtime.cpp)
target_link_libraries(cpp-runtime PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-integer cpp_runtime_integer.cpp)
target_link_libraries(cpp-runtime-integer PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-integer-transfer cpp_runtime_integer_transfer.cpp)
target_link_libraries(cpp-runtime-integer-transfer PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-fixed-filters cpp_runtime_fixed_filters.cpp)
target_link_libraries(cpp-runtime-fixed-filters PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-event-clock cpp_runtime_event_clock.cpp)
target_link_libraries(cpp-runtime-event-clock PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-clock cpp_runtime_clock.cpp)
target_link_libraries(cpp-runtime-clock PRIVATE DSPLab::runtime)

add_executable(cpp-ui-plotter cpp_ui_plotter.cpp)
target_link_libraries(cpp-ui-plotter PRIVATE DSPLab::analysis)

add_executable(cpp-ui-spectrum cpp_ui_spectrum.cpp)
target_link_libraries(cpp-ui-spectrum PRIVATE DSPLab::analysis)

add_executable(cpp-ui-scalar-widgets cpp_ui_scalar_widgets.cpp)
target_link_libraries(cpp-ui-scalar-widgets PRIVATE DSPLab::analysis)

add_executable(cpp-runtime-fixed-fifo cpp_runtime_fixed_fifo.cpp)
target_link_libraries(cpp-runtime-fixed-fifo PRIVATE DSPLab::runtime)

add_executable(cpp-runtime-word-bits cpp_runtime_word_bits.cpp)
target_link_libraries(cpp-runtime-word-bits PRIVATE DSPLab::runtime)

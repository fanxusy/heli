cmake_minimum_required(VERSION 3.16)

project(heli VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 5.12 REQUIRED COMPONENTS Core Network Widgets)

add_library(heli-common INTERFACE)
target_include_directories(heli-common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src/common)
target_link_libraries(heli-common INTERFACE Qt5::Core Qt5::Network)

add_executable(heli-service src/service/main.cpp)
target_link_libraries(heli-service PRIVATE heli-common)

add_executable(heli-ui src/ui/main.cpp)
target_link_libraries(heli-ui PRIVATE heli-common Qt5::Widgets)

foreach(target heli-service heli-ui)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    endif()
endforeach()

install(TARGETS heli-service heli-ui RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING)
    add_executable(heli-pinyin-input-test tests/pinyin-input-smoke.cpp)
    target_include_directories(heli-pinyin-input-test PRIVATE src/ui)
    target_link_libraries(heli-pinyin-input-test PRIVATE Qt5::Widgets)
    add_test(NAME pinyin-input COMMAND heli-pinyin-input-test)
    set_tests_properties(pinyin-input PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        SKIP_RETURN_CODE 77)
endif()

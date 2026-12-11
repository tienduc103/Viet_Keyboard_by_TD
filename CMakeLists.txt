cmake_minimum_required(VERSION 3.20)
project(VietKeyboard VERSION 0.3.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(U third_party/unikey)
add_library(viet_keyboard_engine SHARED native/bridge.cpp
    ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
    ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
target_include_directories(viet_keyboard_engine PRIVATE ${U})
target_compile_definitions(viet_keyboard_engine PRIVATE UNIKEYHOOK)
# WIN32 selects the old GUI hook structures; _WIN32 keeps portable Windows
# charset support. We use our own host, without the obsolete UniKey GUI.
if(MSVC)
    target_compile_options(viet_keyboard_engine PRIVATE /UWIN32 /utf-8)
else()
    target_compile_options(viet_keyboard_engine PRIVATE -UWIN32)
endif()
if(WIN32)
    set_target_properties(viet_keyboard_engine PROPERTIES PREFIX "")
    add_executable(VietKeyboard WIN32 native/windows_host.cpp
        ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
        ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
    target_include_directories(VietKeyboard PRIVATE ${U})
    target_compile_definitions(VietKeyboard PRIVATE UNIKEYHOOK)
    target_link_libraries(VietKeyboard PRIVATE user32 gdi32 shell32 ole32 oleaut32 uuid advapi32 normaliz wtsapi32 crypt32)
    if(MSVC)
        target_compile_options(VietKeyboard PRIVATE /UWIN32 /utf-8)
    else()
        target_compile_options(VietKeyboard PRIVATE -UWIN32)
        target_link_options(VietKeyboard PRIVATE -municode)
    endif()
    add_library(VietKeyboard_TSF SHARED native/tsf_service.cpp native/tsf_service.def
        ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
        ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
    set_target_properties(VietKeyboard_TSF PROPERTIES PREFIX "" OUTPUT_NAME "VietKeyboard.TSF")
    target_include_directories(VietKeyboard_TSF PRIVATE ${U})
    target_compile_definitions(VietKeyboard_TSF PRIVATE UNIKEYHOOK)
    target_link_libraries(VietKeyboard_TSF PRIVATE user32 ole32 oleaut32 uuid advapi32 normaliz)
    if(MSVC)
        target_compile_options(VietKeyboard_TSF PRIVATE /UWIN32 /utf-8)
    else()
        target_compile_options(VietKeyboard_TSF PRIVATE -UWIN32)
    endif()
endif()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    enable_testing()
    add_test(NAME viet-keyboard-tests COMMAND ${Python3_EXECUTABLE}
        -m unittest discover -s tests -v)
    set_tests_properties(viet-keyboard-tests PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        ENVIRONMENT "VIETKB_ENGINE=$<TARGET_FILE:viet_keyboard_engine>")
endif()
if(WIN32)
    enable_testing()
    add_test(NAME viet-keyboard-native COMMAND VietKeyboard --self-test)
    if(Python3_FOUND)
        add_test(NAME viet-keyboard-tsf COMMAND ${Python3_EXECUTABLE} scripts/test_tsf.py)
        set_tests_properties(viet-keyboard-tsf PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            ENVIRONMENT "VIETKB_TSF=$<TARGET_FILE:VietKeyboard_TSF>")
        add_test(NAME viet-keyboard-personal COMMAND ${Python3_EXECUTABLE} scripts/test_personal_native.py)
        set_tests_properties(viet-keyboard-personal PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            ENVIRONMENT "VIETKB_HOST=$<TARGET_FILE:VietKeyboard>")
    endif()
endif()

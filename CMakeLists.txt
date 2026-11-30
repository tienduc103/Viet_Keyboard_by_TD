cmake_minimum_required(VERSION 3.20)
project(VietGPT VERSION 0.3.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(U third_party/unikey)
add_library(vietgpt_engine SHARED native/bridge.cpp
    ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
    ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
target_include_directories(vietgpt_engine PRIVATE ${U})
target_compile_definitions(vietgpt_engine PRIVATE UNIKEYHOOK)
# WIN32 selects the old GUI hook structures; _WIN32 keeps portable Windows
# charset support. We use our own host, without the obsolete UniKey GUI.
if(MSVC)
    target_compile_options(vietgpt_engine PRIVATE /UWIN32 /utf-8)
else()
    target_compile_options(vietgpt_engine PRIVATE -UWIN32)
endif()
if(WIN32)
    set_target_properties(vietgpt_engine PROPERTIES PREFIX "")
    add_executable(VietGPT WIN32 native/windows_host.cpp
        ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
        ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
    target_include_directories(VietGPT PRIVATE ${U})
    target_compile_definitions(VietGPT PRIVATE UNIKEYHOOK)
    target_link_libraries(VietGPT PRIVATE user32 gdi32 shell32 ole32 oleaut32 uuid advapi32 normaliz wtsapi32 crypt32)
    if(MSVC)
        target_compile_options(VietGPT PRIVATE /UWIN32 /utf-8)
    else()
        target_compile_options(VietGPT PRIVATE -UWIN32)
        target_link_options(VietGPT PRIVATE -municode)
    endif()
    add_library(VietGPT_TSF SHARED native/tsf_service.cpp native/tsf_service.def
        ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
        ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
    set_target_properties(VietGPT_TSF PROPERTIES PREFIX "" OUTPUT_NAME "VietGPT.TSF")
    target_include_directories(VietGPT_TSF PRIVATE ${U})
    target_compile_definitions(VietGPT_TSF PRIVATE UNIKEYHOOK)
    target_link_libraries(VietGPT_TSF PRIVATE user32 ole32 oleaut32 uuid advapi32 normaliz)
    if(MSVC)
        target_compile_options(VietGPT_TSF PRIVATE /UWIN32 /utf-8)
    else()
        target_compile_options(VietGPT_TSF PRIVATE -UWIN32)
    endif()
endif()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    enable_testing()
    add_test(NAME vietgpt-tests COMMAND ${Python3_EXECUTABLE}
        -m unittest discover -s tests -v)
    set_tests_properties(vietgpt-tests PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        ENVIRONMENT "VIETGPT_ENGINE=$<TARGET_FILE:vietgpt_engine>")
endif()
if(WIN32)
    enable_testing()
    add_test(NAME vietgpt-native COMMAND VietGPT --self-test)
    if(Python3_FOUND)
        add_test(NAME vietgpt-tsf COMMAND ${Python3_EXECUTABLE} scripts/test_tsf.py)
        set_tests_properties(vietgpt-tsf PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            ENVIRONMENT "VIETGPT_TSF=$<TARGET_FILE:VietGPT_TSF>")
        add_test(NAME vietgpt-personal COMMAND ${Python3_EXECUTABLE} scripts/test_personal_native.py)
        set_tests_properties(vietgpt-personal PROPERTIES
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            ENVIRONMENT "VIETGPT_HOST=$<TARGET_FILE:VietGPT>")
    endif()
endif()


cmake_minimum_required(VERSION 3.20)

project(OS_DLK_10_Group5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

# Core modules
set(CORE_SOURCES)

foreach(SOURCE IN ITEMS
    src/core/banker.cpp
    src/core/detection.cpp
    src/core/recovery.cpp
    src/csv/csv.cpp
)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}")
        list(APPEND CORE_SOURCES ${SOURCE})
    endif()
endforeach()

if(CORE_SOURCES)
    add_library(osdlk_core STATIC ${CORE_SOURCES})

    target_include_directories(osdlk_core PUBLIC
        src
        src/core
        src/csv
    )
else()
    add_library(osdlk_core INTERFACE)
endif()

# Qt GUI
option(OSDLK_BUILD_GUI "Build Qt GUI" ON)

if(OSDLK_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)

    add_executable(OS_DLK_10
        src/gui/main.cpp
    )

    set_target_properties(OS_DLK_10 PROPERTIES
        AUTOMOC ON
        AUTOUIC ON
        AUTORCC ON
    )

    target_link_libraries(OS_DLK_10 PRIVATE
        Qt6::Widgets
        osdlk_core
    )
endif()

# Unit tests
if(BUILD_TESTING)
    foreach(TEST_NAME IN ITEMS
        banker
        detection
        recovery
        csv
        integration
   )
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_${TEST_NAME}.cpp")
            add_executable(test_${TEST_NAME}
                tests/test_${TEST_NAME}.cpp
            )

            target_link_libraries(test_${TEST_NAME}
                PRIVATE osdlk_core
            )

            add_test(
                NAME ${TEST_NAME}
                COMMAND test_${TEST_NAME}
            )

            set_tests_properties(${TEST_NAME} PROPERTIES
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            )
        endif()
    endforeach()
endif()

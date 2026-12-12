# file(GLOB_RECURSE PROJECT_FILES CONFIGURE_DEPENDS
#     "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
#     "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp"
# ) # Automatically Scan Files

set(TARGET_NAME Nexora)

add_executable(${TARGET_NAME}
    main.cpp
    app/App.cpp
    core/Directory/Directory.cpp
    core/Java/Java.cpp
    core/Launch/Launch.cpp
    core/Launch/Dependencies.cpp
    core/Download/Download.cpp
    core/MessageBox/MessageBox.cpp
    # ${PROJECT_FILES} # Add Scanned Files
)

target_link_libraries(${TARGET_NAME}
    PRIVATE
        SDL3::SDL3
        Slint::Slint
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SOUP REQUIRED IMPORTED_TARGET libsoup-3.0)
    target_link_libraries(Nexora PRIVATE PkgConfig::SOUP)
    find_package(Fontconfig REQUIRED)
    target_link_libraries(slint_cpp INTERFACE Fontconfig::Fontconfig)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJCXX)
    set_source_files_properties(core/Download/Download.cpp PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(Nexora PROPERTIES OBJCXX_STANDARD 23)
    find_library(FOUNDATION Foundation REQUIRED)
    target_link_libraries(Nexora PRIVATE ${FOUNDATION})
    find_package(OpenGL REQUIRED)
    target_link_libraries(slint_cpp INTERFACE OpenGL::GL)
endif()

slint_target_sources(${TARGET_NAME}
    "${PROJECT_SOURCE_DIR}/assets/ui"
)

target_include_directories(${TARGET_NAME}
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
        ${PROJECT_SOURCE_DIR}/include
)

if(WIN32)
    target_link_libraries(Nexora PRIVATE winhttp)
    set_target_properties(${TARGET_NAME} PROPERTIES
        WIN32_EXECUTABLE ON
    )
endif()

set_target_properties(${TARGET_NAME} PROPERTIES
    OUTPUT_NAME "Nexora"
)

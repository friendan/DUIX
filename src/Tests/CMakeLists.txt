project(DuiLibTests)

file(GLOB SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

# 控制台程序：场景名走命令行参数，结果走 stdout / 退出码
add_executable(DuiLibTests ${SOURCES})
target_link_libraries(DuiLibTests DuiLib)

if(DUILIB_TESTS_ASAN)
    target_compile_definitions(DuiLibTests PRIVATE DUILIB_TESTS_ASAN=1)
    add_custom_command(TARGET DuiLibTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DUILIB_ASAN_RUNTIME_DLL}" "$<TARGET_FILE_DIR:DuiLibTests>")
endif()

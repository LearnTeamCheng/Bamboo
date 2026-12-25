include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)


# add_executable(BambooTests
#     # TestMain.cpp

#     Core/RefTest.cpp
# )

# 自动查找 Tests 目录下所有测试源文件
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
# GL 探针需要真实上下文，作为 opt-in 独立目标；不要混入无窗口的 CPU 测试。
list(FILTER TEST_SOURCES EXCLUDE REGEX "[/\\\\]GL[/\\\\]")

add_executable(BambooTests
    ${TEST_SOURCES}
)


target_link_libraries(BambooTests
    PRIVATE
        Bamboo
       # GTest::gtest
        GTest::gtest_main
)


target_compile_features(BambooTests
    PRIVATE
        cxx_std_20
)


include(GoogleTest)

gtest_discover_tests(BambooTests)

# Gameplay 规则测试直接编译 Sandbox 的纯 C++ BreakoutGame 源文件（无 GL/窗口/ECS 依赖）。
target_sources(BambooTests PRIVATE "${CMAKE_SOURCE_DIR}/Sandbox/BreakoutDemo/BreakoutGame.cpp")

option(BAMBOO_BUILD_GL_TESTS "Build opt-in OpenGL render regression tests (requires OpenGL 4.5)" OFF)

if(BAMBOO_BUILD_GL_TESTS)
    file(GLOB_RECURSE GL_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/GL/*.cpp"
    )

    add_executable(BambooGLTests
        ${GL_TEST_SOURCES}
    )

    target_link_libraries(BambooGLTests
        PRIVATE
            Bamboo
            GTest::gtest_main
    )

    target_compile_features(BambooGLTests
        PRIVATE
            cxx_std_20
    )

    gtest_discover_tests(BambooGLTests PROPERTIES LABELS gl)
endif()
